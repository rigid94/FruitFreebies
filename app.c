// FruitFreebies: free stuff near you on the phone. The list is Trash Nothing's public posts ("offers") around a ZIP
// code, through its documented API (https://trashnothing.com/developer) with the player's own API key; choosing a
// row shows the listing with its photo, and the listing's page opens in the PS5's browser. While the game runs, the
// app asks for the newest listings every few minutes and shows a toast when there is a new one.
// Texts, ints, pages and pictures: see layout.py.
// Files in the app's folder: key.txt (the API key: typed in Settings, or put there over FTP; read before each
// request). The log never holds the key, an address's query, or what was typed.
// Test triggers (empty files in the app's folder): "probe" asks for the list and logs how it went, "sample" fills
// the list with made-up rows (to look at the screens without a key), "probetoast" shows a sample alert.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "phone.h"
#include "proto.h"
#include "app_gen.h"
#include "feed.h"
#include "fetch.h"
#include "pic.h"

enum { T_STATUS, T_TITLE, T_BODY, T_RADIUS, T_META, T_ZIP, T_ALERTS, T_WORDS, T_PHOTO, T_KEY };
enum { I_MORE = 2 };
enum { PAGE_LIST, PAGE_SETTINGS, PAGE_ITEM };
enum { ASK_NONE, ASK_ZIP, ASK_WORDS, ASK_KEY, ASK_SEARCH };
enum { JOB_LIST, JOB_CHECK, JOB_PHOTO };
#define KNOWN 256               // listings already seen by the alert check (their ids)
#define FIRST_CHECK_S 20        // the first check after the app starts: it only notes what is there
#define DEV_PAGE "https://trashnothing.com/app/developer"
static const int RADII[] = {5, 10, 25, 50}, EVERY[] = {0, 5, 15, 30, 60};

struct req { int kind, gen; char url[1400]; };
struct res { int net, status, parsed; struct feed *f; uint8_t *pic; char why[200]; };

// everything here belongs to the main loop (app_init, app_tick, app_event and the jobs' done callbacks)
static char zip[8], words[128], key[160], query[100], zip_note[40];
static double home_lat, home_lon;
static int have_home, radius = 10, every = 15;
static struct feed *feed;       // the list on the phone (NULL: none yet)
static int searching, list_gen, list_out, check_out, dirty = 1, stale, sample;
static int sel = -1, photo_i, photo_gen;
static char status[300] = " ", photo_note[48] = " ";
static long long seen_when, newest_when;   // listings newer than seen_when show as new; newest_when: the newest in the list
static char known[KNOWN][24]; static int nknown, known_at, baseline, area_gen;   // area_gen: counts changes of the place asked about
static double next_check = -1, paint_t, tick_now;
static int asking;
static char toast_title[64], toast_body[200]; static double toast_until;
static uint8_t shown_pic[PIC_BYTES];

#ifdef FB_TEST   // the PC test (tests/test_app.c) sets the clock and reads what the app did
long long test_wall; int test_toasts; char test_toast_body[200], test_opened[300];
static long long wall(void) { return test_wall; }
#else
static long long wall(void) { return (long long)time(NULL); }
#endif

// ---- settings
static void load_key(void) {
    char path[300], line[sizeof key] = ""; snprintf(path, sizeof path, "%s/key.txt", phone_dir());
    FILE *f = fopen(path, "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    size_t a = strspn(line, " \t\r\n"), n = strlen(line);
    while (n > a && strchr(" \t\r\n", line[n - 1])) line[--n] = 0;
    snprintf(key, sizeof key, "%s", line + a);
}
static int save_key(const char *k) {
    char path[300]; snprintf(path, sizeof path, "%s/key.txt", phone_dir());
    FILE *f = fopen(path, "w"); if (!f) return -1;
    int bad = fprintf(f, "%s\n", k) < 0; bad |= fclose(f) != 0;
    chmod(path, 0600);
    return bad ? -1 : 0;
}
static int pick_of(const int *set, int n, int v, int fallback) { for (int i = 0; i < n; i++) if (set[i] == v) return v; return fallback; }
static int step_of(const int *set, int n, int v, int by) { int i = 0; while (i < n && set[i] != v) i++; i = (i + n + by) % n; return set[i]; }
static void set_status(const char *s) { snprintf(status, sizeof status, "%s", s); }
// The line that says what is missing before a list can be asked for; NULL: nothing.
static const char *missing(void) {
    load_key();
    if (!key[0]) return "Add your Trash Nothing API key in Settings to see what's free near you.";
    if (!have_home) return "Set your ZIP code in Settings to see what's free near you.";
    return NULL;
}

// ---- alerts
static int known_has(const char *id) { for (int i = 0; i < nknown; i++) if (!strcmp(known[i], id)) return 1; return 0; }
static void known_add(const char *id) {
    if (known_has(id)) return;
    snprintf(known[known_at], sizeof known[0], "%s", id); known_at = (known_at + 1) % KNOWN; if (nknown < KNOWN) nknown++;
}
static void known_forget(void) { nknown = known_at = baseline = 0; area_gen++; }   // (another place: a check still out is for the old one)
static void toast(const char *title, const char *body) {
    snprintf(toast_title, sizeof toast_title, "%s", title); snprintf(toast_body, sizeof toast_body, "%s", body);
    toast_until = tick_now + 15;   // (the game takes one toast every 2 seconds, from every app together: it is tried until then)
}
static void toast_tick(double now) {
    if (!toast_body[0]) return;
#ifdef FB_TEST
    (void)now; test_toasts++; snprintf(test_toast_body, sizeof test_toast_body, "%s", toast_body); toast_body[0] = 0;
#else
    int r = phone_toast(toast_title, toast_body);
    if (r == PHONE_TOAST_LIMITED || r == PHONE_TOAST_BUSY) { if (now < toast_until) return; }
    else if (r) {   // no game toast (no game, an older FruitBasket): the console's own popup
        char m[300]; snprintf(m, sizeof m, "%s: %s", toast_title, toast_body);
        if (phone_notify(m) == -2 && now < toast_until) return;
    }
    phone_log("alert shown (toast result %d)", r);
    toast_body[0] = 0;
#endif
}

// ---- requests (the work runs on the SDK's worker thread; done comes back on the main loop)
static void *work(void *arg) {
    struct req *q = arg; struct res *r = calloc(1, sizeof *r); if (!r) return NULL;
    char *body = NULL; size_t n = 0;
    r->net = fetch(q->url, &body, &n, q->kind == JOB_PHOTO ? 8u << 20 : 2u << 20, &r->status, r->why, sizeof r->why);
    if (!r->net && r->status == 200) {
        if (q->kind == JOB_PHOTO) {
            r->pic = malloc(PIC_BYTES); r->parsed = r->pic ? pic_decode(body, n, r->pic) : -3;
            if (r->parsed) { free(r->pic); r->pic = NULL; }
        } else {
            r->f = malloc(sizeof *r->f); r->parsed = r->f ? parse_feed(body, r->f) : -1;
            if (r->parsed < 0) { free(r->f); r->f = NULL; }
        }
    }
    free(body);
    return r;
}
// The line for a request that didn't give a list.
static void failure_text(char *out, size_t cap, const struct res *r) {
    if (!r) snprintf(out, cap, "Out of memory.");
    else if (r->net) snprintf(out, cap, "Couldn't reach Trash Nothing: %s.", net_strerror(r->net));
    else if (r->status == 401 || r->status == 403) snprintf(out, cap, "Trash Nothing refused the API key. Check it in Settings.");
    else if (r->status == 429) snprintf(out, cap, "Trash Nothing says too many requests. Try again in a few minutes.");
    else if (r->status != 200) snprintf(out, cap, "Trash Nothing answered %d. Try again later.", r->status);
    else snprintf(out, cap, "Trash Nothing's answer couldn't be read.");
}
static void list_status(void) {
    char more[48] = "";
    if (feed->pages > 1) snprintf(more, sizeof more, " Page %d of %d.", feed->page < 1 ? 1 : feed->page, feed->pages);
    if (searching && !feed->n) snprintf(status, sizeof status, "Nothing free matches \"%s\" within %d miles of %s.", query, radius, zip);
    else if (searching) snprintf(status, sizeof status, "%d free item%s matching \"%s\" within %d miles of %s.%s", feed->total > feed->n ? feed->total : feed->n, feed->total == 1 ? "" : "s", query, radius, zip, more);
    else if (!feed->n) snprintf(status, sizeof status, "Nothing free is listed within %d miles of %s right now.", radius, zip);
    else snprintf(status, sizeof status, "%d free item%s within %d miles of %s, newest first.%s", feed->total > feed->n ? feed->total : feed->n, feed->total == 1 && feed->n == 1 ? "" : "s", radius, zip, more);
}
// A new list for the phone (f is kept).
static void take_list(struct feed *f) {
    free(feed); feed = f; dirty = 1; sel = -1; sample = 0;
    newest_when = 0; for (int i = 0; i < f->n; i++) if (f->p[i].when > newest_when) newest_when = f->p[i].when;
    phone_int(I_MORE, f->page < f->pages);
}
static void done(void *result, int st, void *arg) {
    struct req *q = arg; struct res *r = result;
    if (q->kind == JOB_LIST) {
        if (q->gen == list_gen) list_out = 0;
        if (st == PHONE_JOB_DONE && q->gen == list_gen) {
            if (r && r->f) {
                phone_log("list: %d of %d listings, page %d of %d", r->f->n, r->f->total, r->f->page, r->f->pages);
                if (!searching && r->f->page <= 1) { for (int i = 0; i < r->f->n; i++) known_add(r->f->p[i].id); baseline = 1; }
                take_list(r->f); r->f = NULL; list_status();
            } else {
                failure_text(status, sizeof status, r);
                phone_log("list failed: net %d, HTTP %d, read %d %s", r ? r->net : 0, r ? r->status : 0, r ? r->parsed : 0, r ? r->why : "");
            }
        }
    } else if (q->kind == JOB_CHECK) {
        check_out = 0;
        if (st == PHONE_JOB_DONE && r && r->f && q->gen == area_gen) {
            int fresh = 0, hits = 0; const struct post *first = NULL;
            for (int i = 0; i < r->f->n; i++) {
                const struct post *p = &r->f->p[i];
                if (known_has(p->id)) continue;
                fresh++;
                if (baseline && words_match(words, p->title, p->body)) { if (!first) first = p; hits++; }
            }
            for (int i = 0; i < r->f->n; i++) known_add(r->f->p[i].id);
            phone_log("check: %d listings, %d new, %d to tell about%s", r->f->n, fresh, hits, baseline ? "" : " (the first check: noted only)");
            baseline = 1;
            if (first) {
                char body[200], far[24] = "", t[90]; snprintf(t, sizeof t, "%s", first->title);
                if (first->mapped) { char m[16]; miles_text(m, sizeof m, miles_between(home_lat, home_lon, first->lat, first->lon)); snprintf(far, sizeof far, " (%s)", m); }
                if (hits > 1) snprintf(body, sizeof body, "%s%s and %d more", t, far, hits - 1); else snprintf(body, sizeof body, "%s%s", t, far);
                toast("Free near you", body);
            }
            // the phone's list follows while nobody is looking at it (the newest listings, as the check asked for them)
            if (fresh && !searching && phone_shown() != 1 && (!feed || feed->page <= 1) && !list_out) { take_list(r->f); r->f = NULL; list_status(); }
        } else if (st == PHONE_JOB_DONE && q->gen == area_gen)
            phone_log("check failed: net %d, HTTP %d, read %d %s", r ? r->net : 0, r ? r->status : 0, r ? r->parsed : 0, r ? r->why : "");
    } else if (st == PHONE_JOB_DONE && q->gen == photo_gen) {
        if (r && r->pic) {
            memcpy(shown_pic, r->pic, PIC_BYTES); phone_picture(PIC_PHOTO, shown_pic, PIC_BYTES);
            int n = feed && sel >= 0 && sel < feed->n ? feed->p[sel].nphotos : 1;
            if (n > 1) snprintf(photo_note, sizeof photo_note, "%d of %d", photo_i + 1, n); else snprintf(photo_note, sizeof photo_note, " ");
        } else {
            snprintf(photo_note, sizeof photo_note, "Couldn't load");
            phone_log("photo failed: net %d, HTTP %d, read %d %s", r ? r->net : 0, r ? r->status : 0, r ? r->parsed : 0, r ? r->why : "");
        }
    }
    if (r) { free(r->f); free(r->pic); free(r); }
    free(q);
}
static int start(struct req *q) {
    if (phone_job(work, q, done) > 0) return 0;
    free(q); return -1;
}
// Ask for a page of the list (page 1: the newest). what: the status line while it loads.
static void ask_list(int page, const char *what) {
    const char *m = missing();
    if (m) { set_status(m); return; }
    struct req *q = calloc(1, sizeof *q); if (!q) return;
    char path[1300]; feed_path(path, sizeof path, key, home_lat, home_lon, radius, page, searching ? query : NULL);
    q->kind = JOB_LIST; q->gen = ++list_gen; snprintf(q->url, sizeof q->url, "https://" API_HOST "%s", path);
    stale = 0;
    if (!start(q)) { list_out = 1; set_status(what); phone_log("list asked: page %d%s", page, searching ? ", a search" : ""); }
    else set_status("Couldn't start the request. Try again.");
}
static void ask_check(void) {
    struct req *q = calloc(1, sizeof *q); if (!q) return;
    char path[1300]; feed_path(path, sizeof path, key, home_lat, home_lon, radius, 1, NULL);
    q->kind = JOB_CHECK; q->gen = area_gen; snprintf(q->url, sizeof q->url, "https://" API_HOST "%s", path);
    if (!start(q)) check_out = 1;
}
static void ask_photo(void) {
    const struct post *p = feed && sel >= 0 && sel < feed->n ? &feed->p[sel] : NULL;
    photo_gen++;
    if (!p || !p->nphotos || sample) { phone_picture(PIC_PHOTO, NULL, 0); snprintf(photo_note, sizeof photo_note, "No photo"); return; }
    struct req *q = calloc(1, sizeof *q); if (!q) return;
    q->kind = JOB_PHOTO; q->gen = photo_gen; snprintf(q->url, sizeof q->url, "%s", p->photo[photo_i]);   // (the photo's own address: no key goes there)
    if (!start(q)) snprintf(photo_note, sizeof photo_note, "Loading..."); else snprintf(photo_note, sizeof photo_note, "Couldn't load");
}

// ---- the screens
static void row_texts(const struct post *p, char *sub, size_t cap) {
    char far[24] = "", ago[32]; ago_text(ago, sizeof ago, wall(), p->when);
    if (p->mapped && have_home) miles_text(far, sizeof far, miles_between(home_lat, home_lon, p->lat, p->lon));
    snprintf(sub, cap, "%s%s%s%s", far, far[0] && ago[0] ? " - " : "", ago, p->nphotos > 1 ? " - photos" : p->nphotos ? " - photo" : "");
}
static void paint(double now) {
    char t[64];
    phone_text(T_STATUS, status);
    snprintf(t, sizeof t, "%d mi", radius); phone_text(T_RADIUS, t);
    phone_text(T_ZIP, zip_note[0] ? zip_note : zip[0] ? zip : "Not set");
    if (every) snprintf(t, sizeof t, "Every %d min", every); else snprintf(t, sizeof t, "Off");
    phone_text(T_ALERTS, t);
    if (!words[0]) snprintf(t, sizeof t, "Everything"); else if (strlen(words) > 20) snprintf(t, sizeof t, "%.18s...", words); else snprintf(t, sizeof t, "%s", words);
    phone_text(T_WORDS, t);
    phone_text(T_KEY, key[0] ? "Set" : "Not set");
    phone_text(T_PHOTO, photo_note);
    if (dirty || now - paint_t > 60) {   // (every minute: "14 min ago" moves on)
        int n = feed ? feed->n : 0;
        for (int i = 0; i < n; i++) {
            const struct post *p = &feed->p[i]; char sub[96]; row_texts(p, sub, sizeof sub);
            phone_list_row(0, i, p->when > seen_when ? 1 : 2, p->title, sub);
        }
        phone_list_count(0, n); dirty = 0; paint_t = now;
    }
}
static void show_item(int i) {
    if (!feed || i < 0 || i >= feed->n) return;
    const struct post *p = &feed->p[i]; char meta[120], far[24] = "", ago[32];
    sel = i; photo_i = 0;
    ago_text(ago, sizeof ago, wall(), p->when);
    if (p->mapped && have_home) miles_text(far, sizeof far, miles_between(home_lat, home_lon, p->lat, p->lon));
    snprintf(meta, sizeof meta, "%s%s%s%s%s", far, far[0] && strcmp(far, "nearby") ? " away" : "", far[0] && ago[0] ? " - " : "", ago[0] ? "listed " : "", ago);
    phone_text(T_TITLE, p->title); phone_text(T_META, meta[0] ? meta : " "); phone_text(T_BODY, p->body[0] ? p->body : "No description.");
    phone_log("opened row %d (%d photo%s)", i, p->nphotos, p->nphotos == 1 ? "" : "s");
    phone_page(PAGE_ITEM);
    ask_photo();
}
// What was in the list has been looked at: from now on only newer listings show as new.
static void mark_seen(void) {
    if (newest_when <= seen_when || searching || sample) return;
    seen_when = newest_when; char t[24]; snprintf(t, sizeof t, "%lld", seen_when);
    phone_pref_set_text("seen", t); dirty = 1;
}
static void make_sample(void) {
    static const char *T[] = {"Oak bookshelf, 5 shelves (Midtown)", "Box of kids' books", "Working microwave", "Moving boxes, about 20", "Bike, needs a new chain", "Houseplants"};
    struct feed *f = calloc(1, sizeof *f); if (!f) return;
    for (int i = 0; i < 6; i++) {
        struct post *p = &f->p[f->n++]; snprintf(p->id, sizeof p->id, "sample%d", i); snprintf(p->title, sizeof p->title, "%s", T[i]);
        snprintf(p->body, sizeof p->body, "A made-up listing, to show how the screens look. Real ones come from Trash Nothing once the API key and ZIP code are set.");
        p->when = wall() - 600 * (i * i + 1); if (have_home) { p->mapped = 1; p->lat = home_lat + 0.01 * (i + 1); p->lon = home_lon - 0.008 * i; }
    }
    f->total = f->n; f->page = f->pages = 1;
    take_list(f); sample = 1; set_status("Six made-up listings (the \"sample\" test)."); phone_log("sample rows");
}

void app_init(void) {
    char t[32];
    phone_pref_text("zip", zip, sizeof zip, ""); phone_pref_text("words", words, sizeof words, "");
    radius = pick_of(RADII, 4, phone_pref_int("radius", 10), 10); every = pick_of(EVERY, 5, phone_pref_int("alerts", 15), 15);
    phone_pref_text("seen", t, sizeof t, "0"); seen_when = atoll(t);
    have_home = zip[0] && !zip_find(zip, &home_lat, &home_lon);
    if (!have_home) zip[0] = 0;
    const char *m = missing();
    set_status(m ? m : "Choose Refresh to see what's free near you.");
    phone_log("started: key %s, ZIP code %s, %d miles, alerts %s", key[0] ? "set" : "not set", have_home ? "set" : "not set", radius, every ? "on" : "off");
    phone_int(I_MORE, 0);
    paint(0);
}
void app_tick(double now) {
    tick_now = now;
    if (next_check < 0) next_check = now + FIRST_CHECK_S;
    if (phone_trigger("probe")) { searching = 0; ask_list(1, "Looking..."); }
    if (phone_trigger("sample")) make_sample();
    if (phone_trigger("probetoast")) toast("Free near you", "Oak bookshelf, 5 shelves (1.2 mi)");
    if (every && now >= next_check && !check_out) {
        next_check = now + every * 60.0;
        load_key();
        if (key[0] && have_home) ask_check();
    }
    toast_tick(now);
    paint(now);
}
static void handle(int ev) {
    if (ev == EV_FB_REFRESH) { searching = 0; ask_list(1, "Looking..."); }
    else if (ev == EV_FB_MORE) { if (feed && feed->page < feed->pages && !sample) ask_list(feed->page + 1, "Loading more..."); }
    else if (ev == EV_FB_SEARCH) { if (!phone_text_input("Search free items", searching ? query : "", 60)) asking = ASK_SEARCH; }
    else if (ev == EV_FB_ZIP) { if (!phone_text_input("ZIP code", zip, 5)) asking = ASK_ZIP; }
    else if (ev == EV_FB_WORDS) { if (!phone_text_input("Alert words, with commas between (empty: everything)", words, 100)) asking = ASK_WORDS; }
    else if (ev == EV_FB_KEY) { if (!phone_text_input("Trash Nothing API key", "", 120)) asking = ASK_KEY; }
    else if (ev == EV_FB_KEYPAGE) { if (phone_open_url(DEV_PAGE)) phone_log("the browser didn't open"); }
    else if (ev == EV_FB_RADIUS || ev == (PHONE_EV_LEFT | EV_FB_RADIUS)) {
        radius = step_of(RADII, 4, radius, ev == EV_FB_RADIUS ? 1 : -1); phone_pref_set_int("radius", radius); stale = 1; known_forget();
    }
    else if (ev == EV_FB_ALERTS || ev == (PHONE_EV_LEFT | EV_FB_ALERTS)) {
        every = step_of(EVERY, 5, every, ev == EV_FB_ALERTS ? 1 : -1); phone_pref_set_int("alerts", every);
        if (every) next_check = tick_now + FIRST_CHECK_S;
    }
    else if (ev == PHONE_EV_TEXT) {
        char t[PHONE_TEXT_MAX * 3 + 1]; int what = asking; asking = ASK_NONE;
        if (phone_text_input_result(t, sizeof t) != PHONE_TEXT_OK) return;
        size_t a = strspn(t, " "), n = strlen(t); while (n > a && t[n - 1] == ' ') t[--n] = 0;
        const char *v = t + a;
        if (what == ASK_ZIP) {
            double la, lo;
            if (!v[0]) return;
            if (zip_find(v, &la, &lo)) { snprintf(zip_note, sizeof zip_note, "Not a ZIP code"); return; }
            snprintf(zip, sizeof zip, "%.5s", v); zip_note[0] = 0; home_lat = la; home_lon = lo; have_home = 1;
            phone_pref_set_text("zip", zip); phone_pref_save(); known_forget(); stale = 1; phone_log("ZIP code set");
            const char *m = missing(); set_status(m ? m : "Choose Refresh to see what's free near you.");
        } else if (what == ASK_WORDS) {
            snprintf(words, sizeof words, "%s", v); phone_pref_set_text("words", words); phone_pref_save();
        } else if (what == ASK_KEY) {
            if (!v[0]) return;
            if (save_key(v)) { phone_log("the key couldn't be saved"); set_status("The key couldn't be saved on the console."); return; }
            load_key(); stale = 1; phone_log("key saved");
            const char *m = missing(); set_status(m ? m : "Choose Refresh to see what's free near you.");
        } else if (what == ASK_SEARCH) {
            snprintf(query, sizeof query, "%s", v); searching = query[0] != 0;
            ask_list(1, searching ? "Searching..." : "Looking...");
        }
    }
    else if (PHONE_EV_IS_ROW(ev)) show_item(PHONE_EV_ROW_OF(ev));
    else if (ev == EV_FB_OPEN) {
        const struct post *p = feed && sel >= 0 && sel < feed->n ? &feed->p[sel] : NULL;
        if (p && p->url[0]) {
#ifdef FB_TEST
            snprintf(test_opened, sizeof test_opened, "%s", p->url);
#endif
            if (phone_open_url(p->url)) phone_log("the browser didn't open");
        }
    }
    else if (ev == EV_FB_PHOTO) {
        const struct post *p = feed && sel >= 0 && sel < feed->n ? &feed->p[sel] : NULL;
        if (p && p->nphotos > 1) { photo_i = (photo_i + 1) % p->nphotos; ask_photo(); }
    }
    else if (ev == PHONE_EV_PAGE(PAGE_LIST)) {
        dirty = 1;   // (the list's rows are the host's, shared by every app: they are filled again)
        if (stale && !missing() && feed && !sample) ask_list(1, "Looking...");
    }
    else if (ev == PHONE_EV_SHOWN) dirty = 1;
    else if (ev == PHONE_EV_HIDDEN) mark_seen();
}
void app_event(int ev) { handle(ev); paint(tick_now); }   // (what the press changed shows at once)
