// live.c - a PC check against Trash Nothing's real server that needs no key: the TLS connection with the certificate
// checked against the built-in roots, and the API's refusal of a request without a key (make live).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fetch.h"
#include "feed.h"

int main(void) {
    char path[1300], url[1400], why[200]; char *body = NULL; size_t n = 0; int status = 0;
    feed_path(path, sizeof path, "not-a-key", 40.7506, -73.9973, 10, 1, NULL);
    snprintf(url, sizeof url, "https://" API_HOST "%s", path);
    int e = fetch(url, &body, &n, 1 << 20, &status, why, sizeof why);
    printf("posts with a made-up key: result %d (%s), HTTP %d, %zu bytes %s\n", e, net_strerror(e), status, n, why);
    if (e || status != 401) { printf("live: FAILED (expected a certificate that checks out and HTTP 401)\n"); return 1; }
    free(body);
    printf("live: ok\n");
    return 0;
}
