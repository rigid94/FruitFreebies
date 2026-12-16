// feed.h - FruitFreebies without the phone: reading Trash Nothing's lists of posts (JSON), the request's address,
// ZIP code -> place, distance, "14 min ago", the alert words. Kept apart from the phone so a PC can test it:
// tests/test_feed.c, `make test`.
#pragma once
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "zips_gen.h"

#define MAX_POSTS 24            // a page of the list (the phone's list has up to 32 rows)
#define MAX_PHOTOS 6
#define API_HOST "trashnothing.com"
#define API_BASE "/api/v1.4"

struct post {
    char id[24], title[200], body[480], url[256], date[32], outcome[24];   // (json_string keeps 8 bytes of each as room for a cut)
    long long when;             // the post's date, Unix seconds (0: not said)
    int mapped; double lat, lon;
    int nphotos; char photo[MAX_PHOTOS][256];
};
struct feed { int n, total, page, pages; struct post p[MAX_POSTS]; };

// ---- JSON (the same small reader as FruitTube's)
static int js_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
// The byte after the object or array that starts at p; NULL when the text ends first.
static const char *json_skip(const char *p) {
    int depth = 0, in = 0;
    for (; *p; p++) {
        if (in) { if (*p == '\\' && p[1]) p++; else if (*p == '"') in = 0; }
        else if (*p == '"') in = 1;
        else if (*p == '{' || *p == '[') depth++;
        else if (*p == '}' || *p == ']') { if (--depth <= 0) return depth ? NULL : p + 1; }
    }
    return NULL;
}
// The value of `key` in the object a..b, the object's own keys only (not those of what it holds); NULL: none.
static const char *json_key(const char *a, const char *b, const char *key) {
    int depth = 0; size_t kl = strlen(key);
    for (const char *p = a; p < b; p++) {
        if (*p == '"') {
            const char *s = p + 1, *e = s;
            while (e < b && *e != '"') e += (*e == '\\' && e + 1 < b) ? 2 : 1;
            if (e >= b) return NULL;
            const char *v = e + 1; while (v < b && js_space(*v)) v++;
            if (depth == 1 && v < b && *v == ':' && (size_t)(e - s) == kl && !memcmp(s, key, kl)) {
                for (v++; v < b && js_space(*v); v++) {}
                return v < b ? v : NULL;
            }
            p = e;
        } else if (*p == '{' || *p == '[') depth++;
        else if (*p == '}' || *p == ']') depth--;
    }
    return NULL;
}
static int js_hex4(const char *p) {
    int v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        v = v * 16 + d;
    }
    return v;
}
static size_t js_utf8(char *o, unsigned cp) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | (cp >> 6 & 63)); o[2] = (char)(0x80 | (cp & 63)); return 3; }
    o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | (cp >> 12 & 63)); o[2] = (char)(0x80 | (cp >> 6 & 63)); o[3] = (char)(0x80 | (cp & 63)); return 4;
}
// What the phone's text can't take: characters its font is taken not to have (emoji and their joiners) or that only
// steer text are left out, typographic quotes and dashes become plain ones, and "~" (the game's text codes start and
// end with it: a stray one breaks the codes after it) becomes "-". 0: leave the character out.
static unsigned phone_char(unsigned c) {
    if (c == '~') return '-';
    if (c == 0x2018 || c == 0x2019) return '\'';
    if (c == 0x201C || c == 0x201D) return '"';
    if (c == 0x2013 || c == 0x2014) return '-';
    if (c == 0xA0) return ' ';
    if (c < 0x20 || c == 0x7F || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F)
        || (c >= 0x2600 && c <= 0x27BF) || (c >= 0x2B00 && c <= 0x2BFF) || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF || c == 0xFFFD
        || c == 0x20E3 || (c >= 0x1F000 && c <= 0x1FAFF) || c >= 0xE0000) return 0;
    return c;
}
// The JSON string at p (its opening quote) as text for the phone in out: UTF-8, cut at a whole character with "..."
// when it doesn't fit, line breaks and runs of spaces as one space, no space at either end.
static void json_string(char *out, size_t cap, const char *p) {
    size_t n = 0; int space = 0, cut = 0; out[0] = 0;
    if (!p || *p != '"' || cap < 8) return;
    for (p++; *p && *p != '"'; p++) {
        unsigned char c = (unsigned char)*p; unsigned cp;
        if (c == '\\' && p[1]) {
            p++;
            if (*p == 'u') {
                int u = js_hex4(p + 1); if (u < 0) break;
                p += 4; cp = (unsigned)u;
                if (cp >= 0xD800 && cp < 0xDC00 && p[1] == '\\' && p[2] == 'u') {   // a surrogate pair
                    int lo = js_hex4(p + 3);
                    if (lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + ((unsigned)lo - 0xDC00); p += 6; }
                }
                if (cp >= 0xD800 && cp < 0xE000) cp = '?';
            } else cp = (*p == 'n' || *p == 'r' || *p == 't' || *p == 'b' || *p == 'f') ? ' ' : (unsigned char)*p;
        } else if (c < 0x80) cp = c;
        else {   // a UTF-8 sequence
            int len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1, ok = len > 1;
            cp = len == 4 ? c & 7u : len == 3 ? c & 15u : c & 31u;
            for (int i = 1; i < len && ok; i++) { ok = ((unsigned char)p[i] & 0xC0) == 0x80; cp = cp << 6 | ((unsigned char)p[i] & 63u); }
            if (!ok) cp = '?'; else p += len - 1;
        }
        if (cp < 0x20 || cp == 0x7F) cp = ' ';
        if (!(cp = phone_char(cp))) continue;
        if (cp == ' ') { space = n > 0; continue; }
        if (n + (size_t)space + 4 + 4 > cap) { cut = 1; break; }   // (room for this character, "..." and the 0)
        if (space) { out[n++] = ' '; space = 0; }
        n += js_utf8(out + n, cp);
    }
    if (cut) { memcpy(out + n, "...", 3); n += 3; }
    out[n] = 0;
}
static double json_number(const char *p, int *ok) {
    char *end = NULL; double v = p ? strtod(p, &end) : 0;
    if (ok) *ok = p && end != p;
    return v;
}

// ---- dates: "2018-02-18T17:11:38" (UTC) -> Unix seconds; 0: not a date
static long long date_seconds(const char *s) {
    int y, mo, d, h, mi, se;
    if (!s || sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
    if (y < 1970 || y > 2200 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 60) return 0;
    y -= mo <= 2;   // days from the civil date (Howard Hinnant's method)
    long long era = y / 400, yoe = y - era * 400, doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (era * 146097 + doe - 719468) * 86400 + h * 3600 + mi * 60 + se;
}
// How long ago `when` was at `now`, as the list shows it.
static void ago_text(char *out, size_t cap, long long now, long long when) {
    long long s = now - when;
    if (!when) snprintf(out, cap, "%s", "");
    else if (s < 90) snprintf(out, cap, "just now");
    else if (s < 3600) snprintf(out, cap, "%lld min ago", s / 60);
    else if (s < 2 * 86400) snprintf(out, cap, "%lld hr ago", s / 3600);
    else snprintf(out, cap, "%lld days ago", s / 86400);
}

// ---- places
// A ZIP code ("30303", spaces around it and a "-1234" after it allowed) -> its area's centre. 0: found.
static int zip_find(const char *text, double *lat, double *lon) {
    while (*text == ' ') text++;
    int n = 0, zip = 0;
    while (n < 5 && text[n] >= '0' && text[n] <= '9') zip = zip * 10 + (text[n++] - '0');
    if (n != 5 || (text[5] && text[5] != ' ' && text[5] != '-')) return -1;
    int a = 0, b = ZIPS_N - 1;
    while (a <= b) {
        int m = (a + b) / 2;
        if (ZIPS[m].zip == zip) { *lat = ZIPS[m].lat / 10000.0; *lon = ZIPS[m].lon / 10000.0; return 0; }
        if (ZIPS[m].zip < zip) a = m + 1; else b = m - 1;
    }
    return -1;
}
// Miles between two points (great circle).
static double miles_between(double lat1, double lon1, double lat2, double lon2) {
    const double R = 3958.8, D = 3.14159265358979323846 / 180;
    double a = sin((lat2 - lat1) * D / 2), b = sin((lon2 - lon1) * D / 2), h = a * a + cos(lat1 * D) * cos(lat2 * D) * b * b;
    return 2 * R * asin(sqrt(h > 1 ? 1 : h));
}
static void miles_text(char *out, size_t cap, double mi) {
    if (mi < 0.1) snprintf(out, cap, "nearby"); else if (mi < 10) snprintf(out, cap, "%.1f mi", mi); else snprintf(out, cap, "%.0f mi", mi);
}

// ---- alert words: "couch, bike ,  tv" - does any of them occur in the post's title or text (any case)? An empty
// list matches every post.
static int words_match(const char *words, const char *title, const char *body) {
    int any = 0;
    for (const char *p = words ? words : ""; *p; ) {
        while (*p == ',' || *p == ' ') p++;
        const char *e = p; while (*e && *e != ',') e++;
        const char *t = e; while (t > p && t[-1] == ' ') t--;
        if (t > p) {
            char w[64]; size_t n = (size_t)(t - p); if (n >= sizeof w) n = sizeof w - 1;
            memcpy(w, p, n); w[n] = 0; any = 1;
            if (strcasestr(title, w) || strcasestr(body, w)) return 1;
        }
        p = e;
    }
    return !any;
}

// ---- the request
static void url_escape(char *out, size_t cap, const char *in) {
    size_t n = 0;
    for (; *in && n + 4 < cap; in++) {
        unsigned char c = (unsigned char)*in;
        if (isalnum(c) || c == '-' || c == '_' || c == '.') out[n++] = (char)c;
        else if (c == ' ') out[n++] = '+';
        else n += (size_t)snprintf(out + n, cap - n, "%%%02X", c);
    }
    out[n] = 0;
}
// The path (with its query) that asks for a page of offers around a point: every public post on Trash Nothing and
// the groups with open archives there, newest first; search: only posts with these words ("" or NULL: all).
// The key is the last parameter, so a log line can keep everything before "&api_key=".
static void feed_path(char *out, size_t cap, const char *key, double lat, double lon, int radius_miles, int page, const char *search) {
    char k[200], q[400] = ""; url_escape(k, sizeof k, key);
    double m = radius_miles * 1609.344; if (m > 80500) m = 80500;   // (the API's largest radius: 50 miles)
    if (search && search[0]) url_escape(q, sizeof q, search);
    snprintf(out, cap, API_BASE "/posts%s?types=offer&sources=trashnothing,open_archive_groups&sort_by=date&outcomes=not-promised&per_page=%d&page=%d"
             "&latitude=%.4f&longitude=%.4f&radius=%.0f%s%s&api_key=%s", q[0] ? "/search" : "", MAX_POSTS, page < 1 ? 1 : page, lat, lon, m,
             q[0] ? "&search=" : "", q, k);
}

// ---- the answer
// One photo object -> the address of a version of it: the smallest one at least 256 pixels on its longer side (what the
// phone shows), else the largest there is.
static void photo_url(const char *a, const char *b, char *out, size_t cap) {
    out[0] = 0;
    const char *im = json_key(a, b, "images");
    if (im && *im == '[') {
        const char *end = json_skip(im);
        for (const char *p = im + 1; end && p < end; ) {
            while (p < end && *p != '{') p++;
            if (p >= end) break;
            const char *e = json_skip(p); if (!e) break;
            char u[256]; json_string(u, sizeof u, json_key(p, e, "url"));
            int w = (int)json_number(json_key(p, e, "width"), NULL), h = (int)json_number(json_key(p, e, "height"), NULL);
            if (!strncmp(u, "https://", 8) && !strstr(u, "...")) { snprintf(out, cap, "%s", u); if ((w > h ? w : h) >= 256) return; }
            p = e;
        }
    }
    if (!out[0]) { char u[256]; json_string(u, sizeof u, json_key(a, b, "url")); if (!strncmp(u, "https://", 8) && !strstr(u, "...")) snprintf(out, cap, "%s", u); }
    if (!out[0]) { char u[256]; json_string(u, sizeof u, json_key(a, b, "thumbnail")); if (!strncmp(u, "https://", 8) && !strstr(u, "...")) snprintf(out, cap, "%s", u); }
}
// Trash Nothing's answer to a posts request. Returns how many posts were read into f (offers only), or -1: the text
// isn't that answer (not JSON, or JSON without "posts": an error page, say).
static int parse_feed(const char *j, struct feed *f) {
    memset(f, 0, sizeof *f);
    while (js_space(*j)) j++;
    if (*j != '{') return -1;
    const char *end = json_skip(j); if (!end) return -1;
    const char *posts = json_key(j, end, "posts"); if (!posts || *posts != '[') return -1;
    const char *pe = json_skip(posts); if (!pe) return -1;
    f->total = (int)json_number(json_key(j, end, "num_posts"), NULL); f->page = (int)json_number(json_key(j, end, "page"), NULL);
    f->pages = (int)json_number(json_key(j, end, "num_pages"), NULL);
    for (const char *p = posts + 1; f->n < MAX_POSTS && p < pe; ) {
        while (p < pe && *p != '{') p++;
        if (p >= pe) break;
        const char *e = json_skip(p); if (!e) break;
        struct post *x = &f->p[f->n]; memset(x, 0, sizeof *x); char type[16], id[40];
        const char *idv = json_key(p, e, "post_id");   // (a string in the documentation, a number in its examples)
        if (idv && *idv == '"') json_string(id, sizeof id, idv); else if (idv) snprintf(id, sizeof id, "%.0f", json_number(idv, NULL)); else id[0] = 0;
        snprintf(x->id, sizeof x->id, "%s", id);
        json_string(type, sizeof type, json_key(p, e, "type"));
        json_string(x->title, sizeof x->title, json_key(p, e, "title"));
        json_string(x->body, sizeof x->body, json_key(p, e, "content"));
        json_string(x->url, sizeof x->url, json_key(p, e, "url"));
        json_string(x->date, sizeof x->date, json_key(p, e, "date"));
        json_string(x->outcome, sizeof x->outcome, json_key(p, e, "outcome"));
        x->when = date_seconds(x->date);
        int ok1, ok2; x->lat = json_number(json_key(p, e, "latitude"), &ok1); x->lon = json_number(json_key(p, e, "longitude"), &ok2);
        x->mapped = ok1 && ok2 && x->lat >= -90 && x->lat <= 90 && x->lon >= -180 && x->lon <= 180;
        const char *ph = json_key(p, e, "photos");
        if (ph && *ph == '[') {
            const char *phe = json_skip(ph);
            for (const char *q = ph + 1; phe && q < phe && x->nphotos < MAX_PHOTOS; ) {
                while (q < phe && *q != '{') q++;
                if (q >= phe) break;
                const char *qe = json_skip(q); if (!qe) break;
                photo_url(q, qe, x->photo[x->nphotos], sizeof x->photo[0]);
                if (x->photo[x->nphotos][0]) x->nphotos++;
                q = qe;
            }
        }
        // the listing's own page: only Trash Nothing's (it is what "Open the listing" hands to the browser)
        if (strncmp(x->url, "https://trashnothing.com/", 25) || strstr(x->url, "...")) x->url[0] = 0;
        if (x->id[0] && x->title[0] && (!type[0] || !strcmp(type, "offer"))) f->n++;
        p = e;
    }
    return f->n;
}
