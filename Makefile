# make            build/freebies.elf (needs FruitBasket running on the console)
# make release    build/install-freebies.elf, the installer
# make send PS5=<console ip>
# make test       the PC tests (no network, no console)
# make live       a PC check against Trash Nothing's real server that needs no key (TLS, certificates)
# make ta         rewrite net/trust_anchors.h from the build image's root certificates
# make check      slug, version, icon and app.json, before a release
APP := freebies
NET_SRCS := net/conn.c net/http.c net/rng.c
APP_SRCS := fetch.c pic.c $(NET_SRCS)
APP_CFLAGS := -Inet -Ivendor/bearssl/inc
APP_LIBS := build/libbearssl.a -lSceNet -lSceRandom
# FruitBasket's source (its SDK builds the app): a clone next to this folder, or FRUITBASKET=/path/to/FruitBasket
FRUITBASKET ?= ../FruitBasket
ifeq ($(wildcard $(FRUITBASKET)/sdk/app.mk),)
$(error FruitBasket not found at $(FRUITBASKET): git clone --branch v0.3.3 https://github.com/hadobedo/FruitBasket next to this folder, or set FRUITBASKET=)
endif
export FRUITBASKET
# make test (the SDK's target) runs our PC tests
APP_TEST := test-pc
include $(FRUITBASKET)/sdk/app.mk

HDRS := feed.h fetch.h pic.h zips_gen.h net/net.h net/trust_anchors.h
$(B)/$(APP).elf: $(B)/libbearssl.a $(HDRS)

# ---- BearSSL (vendor/bearssl, MIT): one static library for the console, one for the PC
BR_SRCS := $(wildcard vendor/bearssl/src/*.c vendor/bearssl/src/*/*.c)
BR_FLAGS := -O2 -w -Ivendor/bearssl/inc -Ivendor/bearssl/src
vpath %.c $(sort $(dir $(BR_SRCS)))
BR_OBJS := $(patsubst %.c,$(B)/br/%.o,$(notdir $(BR_SRCS)))
$(B)/br/%.o: %.c
	@mkdir -p $(B)/br
	@$(CC) -target x86_64-sie-ps5 $(BR_FLAGS) -c -o $@ $<
$(B)/libbearssl.a: $(BR_OBJS)
	@rm -f $@
	@llvm-ar rcs $@ $(BR_OBJS)

# ---- PC builds
HB := $(B)/host
HOSTCC ?= cc
SAN ?= -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_CFLAGS := -std=gnu11 -O1 -g -Wall -Wno-unused-function -D_GNU_SOURCE -I. -Inet -Itests -Ivendor/bearssl/inc -DFB_TESTDATA='"$(CURDIR)/testdata"'
HBR_OBJS := $(patsubst %.c,$(HB)/br/%.o,$(notdir $(BR_SRCS)))
$(HB)/br/%.o: %.c
	@mkdir -p $(HB)/br
	@$(HOSTCC) $(BR_FLAGS) -c -o $@ $<
$(HB)/libbearssl.a: $(HBR_OBJS)
	@rm -f $@
	@ar rcs $@ $(HBR_OBJS)

# the parser and the helpers
$(HB)/test_feed: tests/test_feed.c $(HDRS)
	@mkdir -p $(HB)
	$(HOSTCC) $(HOST_CFLAGS) $(SAN) -o $@ tests/test_feed.c -lm
# the whole app on FruitBasket's desktop phone, with a fake fetch (no network) and the real photo decoder
$(HB)/test_app: tests/test_app.c tests/fake_fetch.c tests/fake_fetch.h app.c pic.c $(HDRS) $(LAYOUT_OUTPUTS)
	@mkdir -p $(HB)/run
	$(HOSTCC) $(HOST_CFLAGS) $(SAN) -DFB_TEST -I$(RT) -I$(B) -I$(DESKTOP) -o $@ $(DESKTOP)/phone.c app.c pic.c tests/fake_fetch.c tests/test_app.c -lm -pthread
test-pc: $(HB)/test_feed $(HB)/test_app
	$(HB)/test_feed
	cd $(HB)/run && ../test_app
	@echo "all tests passed"

$(HB)/live: tests/live.c fetch.c $(NET_SRCS) $(HDRS) $(HB)/libbearssl.a
	$(HOSTCC) $(HOST_CFLAGS) -o $@ tests/live.c fetch.c $(NET_SRCS) $(HB)/libbearssl.a -lm
live: $(HB)/live
	$(HB)/live

ta:
	sh tools/mkta.sh

.PHONY: test-pc live ta
