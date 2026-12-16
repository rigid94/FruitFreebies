// test_app.c - the whole app on a PC: FruitBasket's desktop phone (sdk/desktop), the fake fetch (testdata/) and a set
// clock. Runs in an empty folder (the app writes key.txt there).
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "phone_desktop.h"
#include "app_gen.h"
#include "fake_fetch.h"
#include "pic.h"

extern long long test_wall; extern int test_toasts; extern char test_toast_body[200], test_opened[300];
enum { T_STATUS, T_TITLE, T_BODY, T_RADIUS, T_META, T_ZIP, T_ALERTS, T_WORDS, T_PHOTO, T_KEY };
#define EQ(a, b) do { if (strcmp((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); abort(); } } while (0)
#define HAS(a, b) do { if (!strstr((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" lacks \"%s\"\n", __FILE__, __LINE__, (a), (b)); abort(); } } while (0)
static const struct desktop_screen *s;
static void settle(void) { assert(!desktop_wait_jobs(5000)); desktop_advance(100); desktop_advance(100); }
static void type(int ev, const char *text) {
    desktop_event(ev); assert(desktop_keyboard());
    assert(!desktop_keyboard_finish(PHONE_TEXT_OK, text)); desktop_advance(0);
}

int main(void) {
    remove("key.txt");
    test_wall = 1797379200LL;   // 2026-12-16 00:00:00 UTC
    desktop_start();
    desktop_caps(PH_CAP_EXT | PH_CAP_ROWS | PH_CAP_SHOWN | PH_CAP_TOAST);
    desktop_phone(1, 1, 1);
    s = desktop_screen();
    desktop_advance(0);
    HAS(s->texts[T_STATUS], "API key"); EQ(s->texts[T_KEY], "Not set"); EQ(s->texts[T_ZIP], "Not set");
    EQ(s->texts[T_RADIUS], "10 mi"); EQ(s->texts[T_ALERTS], "Every 15 min"); EQ(s->texts[T_WORDS], "Everything");
    desktop_event(EV_FB_REFRESH); settle();
    assert(!fake_lists); HAS(s->texts[T_STATUS], "API key");        // nothing is asked without a key

    type(EV_FB_KEY, "  test key  ");
    EQ(s->texts[T_KEY], "Set"); HAS(s->texts[T_STATUS], "ZIP code");
    { FILE *f = fopen("key.txt", "r"); char line[64] = ""; assert(f && fgets(line, sizeof line, f)); fclose(f); EQ(line, "test key\n"); }
    type(EV_FB_ZIP, "00000"); EQ(s->texts[T_ZIP], "Not a ZIP code");
    desktop_event(EV_FB_REFRESH); settle(); assert(!fake_lists);    // nor without a place
    type(EV_FB_ZIP, "10001"); EQ(s->texts[T_ZIP], "10001"); HAS(s->texts[T_STATUS], "Refresh");

    // the list
    desktop_event(EV_FB_REFRESH); EQ(s->texts[T_STATUS], "Looking..."); settle();
    assert(fake_lists == 1);
    EQ(fake_last, "https://trashnothing.com/api/v1.4/posts?types=offer&sources=trashnothing,open_archive_groups&sort_by=date&outcomes=not-promised"
                  "&per_page=24&page=1&latitude=40.7506&longitude=-73.9973&radius=16093&api_key=test+key");
    assert(s->row_count == 3);
    EQ(s->rows[0].title, "Oak bookshelf - 5 shelves (Chelsea)"); EQ(s->rows[0].subtitle, "0.4 mi - 14 min ago - photos"); assert(s->rows[0].icon == 1);
    EQ(s->rows[1].title, "Box of kids' books"); EQ(s->rows[1].subtitle, "3 hr ago");
    EQ(s->rows[2].subtitle, "5.7 mi - 3 days ago");
    EQ(s->texts[T_STATUS], "27 free items within 10 miles of 10001, newest first. Page 1 of 2.");
    assert(s->ints[2] == 1);                                       // More results is on

    // an item, its photos, its page in the browser
    desktop_event(PHONE_EV_ROW(0)); desktop_advance(0); assert(s->page == 2);
    EQ(s->texts[T_TITLE], "Oak bookshelf - 5 shelves (Chelsea)"); EQ(s->texts[T_META], "0.4 mi away - listed 14 min ago");
    EQ(s->texts[T_BODY], "Solid oak, a few scratches. Must pick up this week - ground floor."); EQ(s->texts[T_PHOTO], "Loading...");
    settle();
    assert(fake_photos == 1 && s->pictures[PIC_PHOTO].size == PIC_BYTES && s->pictures[PIC_PHOTO].data);
    { // the photo (red over blue, 3:4) sits whole in the square: dark at the sides, red in the upper half, blue below
      uint8_t px[16][4]; const uint8_t *d = s->pictures[PIC_PHOTO].data;
      pic_unpack_block(d + 16 * pic_block_at(1, 32), px); assert(px[0][0] < 40 && px[0][2] < 50);
      pic_unpack_block(d + 16 * pic_block_at(20, 8), px); assert(px[0][0] > 150 && px[0][2] < 90);
      pic_unpack_block(d + 16 * pic_block_at(20, 56), px); assert(px[0][2] > 150 && px[0][0] < 90); }
    EQ(s->texts[T_PHOTO], "1 of 2");
    desktop_event(EV_FB_PHOTO); EQ(s->texts[T_PHOTO], "Loading..."); settle(); EQ(s->texts[T_PHOTO], "2 of 2"); assert(fake_photos == 2);
    desktop_event(EV_FB_OPEN); EQ(test_opened, "https://trashnothing.com/post/9001/oak-bookshelf-5-shelves-chelsea");
    desktop_event(PHONE_EV_PAGE(0)); desktop_advance(0);
    desktop_event(PHONE_EV_ROW(1)); desktop_advance(0); EQ(s->texts[T_BODY], "No description."); EQ(s->texts[T_PHOTO], "No photo"); EQ(s->texts[T_META], "listed 3 hr ago");
    test_opened[0] = 0;
    desktop_event(PHONE_EV_PAGE(0)); desktop_event(PHONE_EV_ROW(2)); desktop_event(EV_FB_OPEN); EQ(test_opened, "");   // (not Trash Nothing's address: not opened)
    desktop_event(PHONE_EV_PAGE(0)); desktop_advance(0);

    // more results, then the newest again
    desktop_event(EV_FB_MORE); settle();
    HAS(fake_last, "&page=2&"); assert(s->row_count == 1); EQ(s->rows[0].title, "Moving boxes"); assert(s->ints[2] == 0);
    HAS(s->texts[T_STATUS], "Page 2 of 2.");
    desktop_event(EV_FB_MORE); settle(); assert(fake_lists == 2);   // no third page
    desktop_event(EV_FB_REFRESH); settle(); assert(fake_lists == 3 && s->row_count == 3);

    // search
    type(EV_FB_SEARCH, "office chair"); settle();
    HAS(fake_last, "/posts/search?"); HAS(fake_last, "&search=office+chair&api_key=");
    assert(s->row_count == 1); EQ(s->rows[0].title, "Office chair"); EQ(s->texts[T_STATUS], "1 free item matching \"office chair\" within 10 miles of 10001.");
    desktop_event(EV_FB_REFRESH); settle(); assert(s->row_count == 3 && !strstr(fake_last, "search"));

    // looked at: after the phone was put away, the same listings no longer show as new
    desktop_phone(1, 0, 0); desktop_phone(1, 1, 1); desktop_advance(0);
    assert(s->rows[0].icon == 2 && s->rows[2].icon == 2);

    // alerts: the phone is away. Everything in the first answer is known already (the list showed it): no toast.
    desktop_phone(1, 0, 0);
    int lists = fake_lists;
    desktop_advance(21000); settle(); assert(fake_lists == lists + 1 && test_toasts == 0);
    // 15 minutes on, two new listings: one toast naming the first, and the list is ready for the next look
    fake_newest = "posts_newer.json"; test_wall += 900;
    desktop_advance(900000); settle();
    assert(fake_lists == lists + 2 && test_toasts == 1); EQ(test_toast_body, "Blue sofa, three seats (1.1 mi) and 1 more");
    desktop_phone(1, 1, 1); desktop_advance(0);
    assert(s->row_count == 3); EQ(s->rows[0].title, "Blue sofa, three seats"); assert(s->rows[0].icon == 1 && s->rows[1].icon == 1 && s->rows[2].icon == 2);
    desktop_phone(1, 0, 0);
    // alert words: a new listing without them stays quiet
    desktop_phone(1, 1, 1); type(EV_FB_WORDS, "couch, sofa"); EQ(s->texts[T_WORDS], "couch, sofa"); desktop_phone(1, 0, 0);
    fake_newest = "posts_newest.json"; test_wall += 900;
    desktop_advance(900000); settle();
    assert(fake_lists == lists + 3 && test_toasts == 1);
    // alerts off: no more checks
    desktop_phone(1, 1, 1);
    desktop_event(PHONE_EV_LEFT | EV_FB_ALERTS); EQ(s->texts[T_ALERTS], "Every 5 min");
    desktop_event(PHONE_EV_LEFT | EV_FB_ALERTS); EQ(s->texts[T_ALERTS], "Off");
    desktop_advance(3600000); settle(); assert(fake_lists == lists + 3);
    desktop_event(EV_FB_ALERTS); desktop_event(EV_FB_ALERTS); EQ(s->texts[T_ALERTS], "Every 15 min");

    // distance: a change asks again when the list comes back on screen
    desktop_event(EV_FB_RADIUS); EQ(s->texts[T_RADIUS], "25 mi");
    lists = fake_lists; desktop_event(PHONE_EV_PAGE(0)); settle();
    assert(fake_lists == lists + 1); HAS(fake_last, "&radius=40234&");
    desktop_event(PHONE_EV_LEFT | EV_FB_RADIUS); desktop_event(PHONE_EV_LEFT | EV_FB_RADIUS); EQ(s->texts[T_RADIUS], "5 mi");
    desktop_event(PHONE_EV_LEFT | EV_FB_RADIUS); EQ(s->texts[T_RADIUS], "50 mi");

    // what can go wrong
    fake_status = 401; desktop_event(EV_FB_REFRESH); settle(); EQ(s->texts[T_STATUS], "Trash Nothing refused the API key. Check it in Settings.");
    fake_status = 429; desktop_event(EV_FB_REFRESH); settle(); HAS(s->texts[T_STATUS], "too many requests");
    fake_status = 0; fake_down = 1; desktop_event(EV_FB_REFRESH); settle(); EQ(s->texts[T_STATUS], "Couldn't reach Trash Nothing: couldn't connect.");
    assert(s->row_count == 2);                                      // the list that was there stays
    fake_down = 0;

    // the "sample" test: made-up rows, no request
    lists = fake_lists; desktop_trigger("sample"); desktop_advance(100); desktop_advance(100);
    assert(s->row_count == 6 && fake_lists == lists); HAS(s->texts[T_STATUS], "made-up");
    desktop_event(PHONE_EV_ROW(0)); desktop_advance(0); EQ(s->texts[T_PHOTO], "No photo");

    desktop_stop();
    remove("key.txt");
    printf("test_app: ok\n");
    return 0;
}
