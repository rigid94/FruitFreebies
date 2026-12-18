# FruitFreebies

Free stuff near you on the GTA VI phone, for [FruitBasket](https://github.com/hadobedo/FruitBasket) on a PS5.

![icon](icon.png)

![FruitFreebies' Settings page on the phone in GTA VI](docs/settings.jpg)

It lists what people are giving away around your ZIP code, newest first, shows each listing with its photos, opens
the listing's page in the PS5's browser, and puts a toast on screen while you play when something new is listed.

The listings come from [Trash Nothing](https://trashnothing.com) through its
[public API](https://trashnothing.com/developer). FruitFreebies is not made by or connected with Trash Nothing, and it
is not the Freebie Alerts app: that app has no public API, so this one reads one of the open sources such apps draw on.

- Free items around a US ZIP code, within 5, 10, 25 or 50 miles, with each one's age and distance
- Search, and more pages
- Photos and the description on the phone's own screen
- Alerts for new listings, for everything or only for words you choose

It needs your own free Trash Nothing API key (below).

## Installing

Needs FruitBasket 0.2.9 or newer. Download `install-freebies.elf` from the
[latest release](https://github.com/rigid94/FruitFreebies/releases/latest) and send it to the console's ELF loader
(port 9021). FruitFreebies then appears on the phone; if all of FruitBasket's app slots are in use, it waits for one.

## Setting it up

1. Make a free API key: sign in on [trashnothing.com/app/developer](https://trashnothing.com/app/developer) and
   register an app there. The key is yours; don't share it.
2. On the phone: FruitFreebies > Settings > API key, and type it. Or put it in a file `key.txt` in
   `/data/fruitbasket/apps/freebies/` on the console (FTP).
3. Settings > ZIP code. US ZIP codes only: the place comes from a table inside the app, nothing is looked up online.
4. Freebies > Refresh.

Settings also has the distance (5, 10, 25 or 50 miles), how often to look for new listings (off, or every 5, 15, 30
or 60 minutes) and alert words: with `couch, bike` only new listings that mention one of them raise a toast.

## What goes where

- Requests go to trashnothing.com only, over TLS with the server's certificate checked (BearSSL and the root
  certificates in `net/trust_anchors.h`). They carry your key, your ZIP code area's centre point and the distance.
- Photos are fetched from the addresses the listings give, without the key.
- The log (`freebies.log` in the app's folder) never holds the key, a request's query, or what you typed.
- To reply to a listing you need a Trash Nothing account: "Open the listing" hands its page to the PS5's browser.

## Building

Needs FruitBasket's source (v0.3.3) next to this folder, or `FRUITBASKET=/path/to/FruitBasket`, and the
[PS5 payload SDK](https://github.com/ps5-payload-dev/sdk).

```
make            # build/freebies.elf
make release    # build/install-freebies.elf, the installer
make test       # PC tests: the parser, and the whole app on FruitBasket's desktop phone with a fake server
make live       # PC check of the TLS connection to the real server (needs no key)
```

Console tests, as empty files in the app's folder: `sample` fills the list with made-up rows (to look at the screens
without a key), `probe` asks for the list and logs how it went, `probetoast` shows a sample alert.

## Credits

- Listings: [Trash Nothing's API](https://trashnothing.com/developer)
- ZIP code areas: the US Census Bureau's 2024 ZCTA Gazetteer file (`tools/make_zips.py`)
- [BearSSL](https://bearssl.org) (MIT) and [stb_image](https://github.com/nothings/stb) (public domain), in `vendor/`
- The network and picture code comes from Fruitcord, the JSON reader from FruitTube

GPL-3.0, see LICENSE.
