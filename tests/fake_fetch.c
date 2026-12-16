// fake_fetch.c - fetch() for the PC test: no network, the answers are files in testdata/ (FB_TESTDATA).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fetch.h"
#include "fake_fetch.h"

#ifndef FB_TESTDATA
#define FB_TESTDATA "testdata"
#endif
char fake_last[1500]; int fake_lists, fake_photos, fake_status, fake_down; const char *fake_newest = "posts.json";

const char *net_strerror(int e) { return e == NET_ECONNECT ? "couldn't connect" : e ? "error" : "ok"; }
void fetch_endpoint(const char *host, int port, int tls) { (void)host; (void)port; (void)tls; }

static int file(const char *name, char **body, size_t *len) {
    char path[400]; snprintf(path, sizeof path, FB_TESTDATA "/%s", name);
    FILE *f = fopen(path, "rb"); if (!f) { fprintf(stderr, "fake_fetch: no %s\n", path); abort(); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1); if (fread(b, 1, (size_t)n, f) != (size_t)n) abort();
    fclose(f); b[n] = 0; *body = b; *len = (size_t)n; return 0;
}
int fetch(const char *url, char **body, size_t *len, size_t max, int *status, char *why, size_t why_n) {
    (void)max; *body = NULL; *len = 0; *status = 0; if (why_n) why[0] = 0;
    if (fake_down) { snprintf(why, why_n, "trashnothing.com: GET /api/v1.4/posts: couldn't connect"); return NET_ECONNECT; }
    if (!strncmp(url, "https://trashnothing.com/img/", 29)) {
        fake_photos++;
        if (strstr(url, "api_key")) { fprintf(stderr, "fake_fetch: the key went to a photo address\n"); abort(); }
        *status = 200; return file("photo.jpg", body, len);
    }
    if (strncmp(url, "https://trashnothing.com/api/v1.4/posts", 39)) { fprintf(stderr, "fake_fetch: unexpected address\n"); abort(); }
    fake_lists++; snprintf(fake_last, sizeof fake_last, "%s", url);
    if (fake_status) { *status = fake_status; *body = strdup("Invalid api_key parameter."); *len = strlen(*body); return 0; }
    *status = 200;
    if (strstr(url, "/posts/search?")) return file("search.json", body, len);
    if (strstr(url, "&page=2&")) return file("page2.json", body, len);
    return file(fake_newest, body, len);
}
