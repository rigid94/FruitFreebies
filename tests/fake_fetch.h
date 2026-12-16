// fake_fetch.h - the PC test's stand-in for fetch.c: answers from testdata/, by what the address asks for.
#pragma once
extern char fake_last[1500];    // the last list address asked for
extern int fake_lists, fake_photos;   // how many list / photo requests came
extern int fake_status;         // not 0: every list request is answered with this HTTP status
extern int fake_down;           // 1: every request fails (no network)
extern const char *fake_newest; // the file that answers "the newest listings" (page 1, no search)
