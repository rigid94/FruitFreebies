// fetch.h - one HTTPS GET into memory, the server's certificate checked (net/: BearSSL and the built-in roots).
#pragma once
#include <stddef.h>
#include "net/net.h"

#define FETCH_AGENT "FruitFreebies/0.1.1 (FruitBasket phone app)"
// url: https://host[:port]/path?query. 0: the server answered: *status (200, 401, ...), *body (malloc'd, 0-terminated,
// the caller frees) and *len. < 0: NET_E* (net.h), nothing to free. why: a line for the log on failure; it never holds
// the address's query (which may carry a key). Redirects to another https address are followed, three at most.
int fetch(const char *url, char **body, size_t *len, size_t max, int *status, char *why, size_t why_n);
// tests: every request goes to this server instead (tls 0: plain); host NULL: back to the real ones
void fetch_endpoint(const char *host, int port, int tls);
