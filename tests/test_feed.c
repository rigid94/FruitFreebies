// test_feed.c - feed.h on a PC: Trash Nothing's answer as its documentation describes it (testdata/), the request's
// address, ZIP codes, distances, times, alert words.
#include <assert.h>
#include "feed.h"

#ifndef FB_TESTDATA
#define FB_TESTDATA "testdata"
#endif
static char *slurp(const char *name) {
    char path[400]; snprintf(path, sizeof path, FB_TESTDATA "/%s", name);
    FILE *f = fopen(path, "rb"); assert(f);
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1); assert(fread(b, 1, (size_t)n, f) == (size_t)n); fclose(f); b[n] = 0; return b;
}
#define EQ(a, b) do { if (strcmp((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); abort(); } } while (0)

int main(void) {
    static struct feed f; char *j = slurp("posts.json");
    assert(parse_feed(j, &f) == 3);   // (the fourth is a "wanted" post)
    assert(f.total == 27 && f.page == 1 && f.pages == 2);
    EQ(f.p[0].id, "9001"); EQ(f.p[0].title, "Oak bookshelf - 5 shelves (Chelsea)");
    EQ(f.p[0].body, "Solid oak, a few scratches. Must pick up this week - ground floor.");   // line break, "~" and the emoji
    EQ(f.p[0].url, "https://trashnothing.com/post/9001/oak-bookshelf-5-shelves-chelsea");
    assert(f.p[0].mapped && fabs(f.p[0].lat - 40.7465) < 1e-6 && fabs(f.p[0].lon + 74.0014) < 1e-6);
    assert(f.p[0].when == date_seconds("2026-12-15T23:46:00") && f.p[0].when == 1797378360LL);
    assert(f.p[0].nphotos == 2);
    EQ(f.p[0].photo[0], "https://trashnothing.com/img/2026-12-15/a1.270x360.jpg");   // the smallest at least 256 on its longer side
    EQ(f.p[0].photo[1], "https://trashnothing.com/img/2026-12-15/a2.375x500.jpg");   // no list of versions: its "url"
    EQ(f.p[1].id, "9002"); EQ(f.p[1].title, "Box of kids' books"); EQ(f.p[1].body, ""); assert(!f.p[1].mapped && !f.p[1].nphotos);
    EQ(f.p[2].title, "Working microwave {800 W}"); EQ(f.p[2].body, "Panasonic, \"works well\". [Brooklyn]");
    EQ(f.p[2].url, "");               // not a Trash Nothing address: never handed to the browser
    free(j);

    static struct feed g;
    assert(parse_feed("<html>Just a moment...</html>", &g) == -1);
    assert(parse_feed("{\"error\": \"x\"}", &g) == -1);
    assert(parse_feed("{\"posts\": [], \"num_posts\": 0}", &g) == 0);
    assert(parse_feed("{\"posts\": [{\"post_id\": 1, \"title\": \"cut off", &g) == -1);
    // a title longer than its room is cut at a whole character, with "..."
    { char big[1200] = "{\"posts\": [{\"post_id\": 5, \"type\": \"offer\", \"title\": \""; for (int i = 0; i < 150; i++) strcat(big, "\xc3\xa9t");
      strcat(big, "\"}]}"); assert(parse_feed(big, &g) == 1); size_t n = strlen(g.p[0].title);
      assert(n < sizeof g.p[0].title && n > 150 && !strcmp(g.p[0].title + n - 3, "...") && ((unsigned char)g.p[0].title[n - 4] & 0xC0) != 0xC0); }

    double la, lo;
    assert(!zip_find("10001", &la, &lo) && fabs(la - 40.7506) < 0.01 && fabs(lo + 73.9973) < 0.01);
    assert(!zip_find(" 30303-1234", &la, &lo) && fabs(la - 33.7528) < 0.01);
    assert(!zip_find("00601", &la, &lo) && !zip_find("99929", &la, &lo));
    assert(zip_find("00000", &la, &lo) && zip_find("1000", &la, &lo) && zip_find("100011", &la, &lo) && zip_find("abcde", &la, &lo) && zip_find("", &la, &lo));

    double d = miles_between(40.7506, -73.9973, 34.1005, -118.4146);   // New York 10001 to Beverly Hills 90210
    assert(d > 2440 && d < 2470);
    assert(miles_between(40.75, -73.99, 40.75, -73.99) < 1e-9);
    char t[64];
    miles_text(t, sizeof t, 0.04); EQ(t, "nearby"); miles_text(t, sizeof t, 1.26); EQ(t, "1.3 mi"); miles_text(t, sizeof t, 24.6); EQ(t, "25 mi");
    ago_text(t, sizeof t, 1000, 960); EQ(t, "just now"); ago_text(t, sizeof t, 1000 + 840, 1000); EQ(t, "14 min ago");
    ago_text(t, sizeof t, 1000 + 3 * 3600 + 5, 1000); EQ(t, "3 hr ago"); ago_text(t, sizeof t, 1000 + 3 * 86400, 1000); EQ(t, "3 days ago");
    ago_text(t, sizeof t, 1000, 0); EQ(t, "");
    assert(date_seconds("1970-01-01T00:00:00") == 0 && date_seconds("2000-03-01T00:00:00") == 951868800LL && !date_seconds("soon") && !date_seconds(NULL));

    assert(words_match("", "Sofa", "") && words_match(" , ", "Sofa", "") && words_match(NULL, "Sofa", ""));
    assert(words_match("couch, SOFA ,bike", "Blue sofa, three seats", "") && words_match("lamp", "Desk", "a lamp too"));
    assert(!words_match("couch, bike", "Blue sofa", "Comfy."));

    char p[1300];
    feed_path(p, sizeof p, "abc 123&x", 40.7506, -73.9973, 10, 1, NULL);
    EQ(p, "/api/v1.4/posts?types=offer&sources=trashnothing,open_archive_groups&sort_by=date&outcomes=not-promised&per_page=24&page=1"
          "&latitude=40.7506&longitude=-73.9973&radius=16093&api_key=abc+123%26x");
    feed_path(p, sizeof p, "k", 33.7528, -84.3902, 50, 3, "kids' bike");
    EQ(p, "/api/v1.4/posts/search?types=offer&sources=trashnothing,open_archive_groups&sort_by=date&outcomes=not-promised&per_page=24&page=3"
          "&latitude=33.7528&longitude=-84.3902&radius=80467&search=kids%27+bike&api_key=k");
    feed_path(p, sizeof p, "k", 0, 0, 90, 0, "");   // (more than the API takes: its largest)
    assert(strstr(p, "&radius=80500&api_key=k") && strstr(p, "&page=1&"));
    printf("test_feed: ok\n");
    return 0;
}
