// fetch.c - one HTTPS GET into memory (fetch.h).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fetch.h"

static char g_host[64]; static int g_port, g_tls;
void fetch_endpoint(const char *host, int port, int tls) { snprintf(g_host, sizeof g_host, "%s", host ? host : ""); g_port = port; g_tls = tls; }

// https://host[:port]/path -> host, port, where the path starts. 0: ok.
static int split(const char *url, char *host, size_t hn, int *port, const char **path) {
    if (strncmp(url, "https://", 8)) return -1;
    const char *h = url + 8, *e = h + strcspn(h, "/?#"), *colon = memchr(h, ':', (size_t)(e - h));
    size_t n = (size_t)((colon ? colon : e) - h);
    if (!n || n >= hn || memchr(h, '@', (size_t)(e - h))) return -1;
    memcpy(host, h, n); host[n] = 0;
    for (size_t i = 0; i < n; i++) { unsigned char c = (unsigned char)host[i]; if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '.' && c != '-') return -1; }
    *port = colon ? atoi(colon + 1) : 443; if (*port < 1 || *port > 65535) return -1;
    *path = *e == '/' ? e : "/";
    for (const char *c = *path; *c; c++) if ((unsigned char)*c <= ' ' || *c == 0x7f) return -1;   // (it goes into the request line)
    return 0;
}

int fetch(const char *url, char **body, size_t *len, size_t max, int *status, char *why, size_t why_n) {
    char cur[1024], host[128]; const char *path; int port;
    *body = NULL; *len = 0; *status = 0; if (why_n) why[0] = 0;
    if (snprintf(cur, sizeof cur, "%s", url) >= (int)sizeof cur) { snprintf(why, why_n, "address too long"); return NET_EPROTO; }
    for (int hop = 0; hop < 4; hop++) {
        if (split(cur, host, sizeof host, &port, &path)) { snprintf(why, why_n, "not an https address"); return NET_EPROTO; }
        http_client *h = g_host[0] ? http_new(g_host, g_port, g_tls) : http_new(host, port, 1);
        if (!h) { snprintf(why, why_n, "out of memory"); return NET_ENOMEM; }
        http_resp r; int e = http_request(h, "GET", path, "User-Agent: " FETCH_AGENT "\r\nAccept: application/json, image/jpeg, image/png\r\nConnection: close\r\n", NULL, 0, &r, max);
        if (e) { snprintf(why, why_n, "%s: %s", host, http_why(h)); http_free(h); return e; }
        char loc[1024];
        if (r.status >= 301 && r.status <= 308 && r.status != 304 && hop < 3 && http_header(&r, "Location", loc, sizeof loc) && !strncmp(loc, "https://", 8)) {
            snprintf(cur, sizeof cur, "%s", loc); http_resp_free(&r); http_free(h); continue;
        }
        *status = r.status; *body = r.body; *len = r.len; r.body = NULL;
        http_resp_free(&r); http_free(h);
        return NET_OK;
    }
    snprintf(why, why_n, "too many redirects"); return NET_EPROTO;
}
