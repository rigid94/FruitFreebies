#!/usr/bin/env python3
"""FruitFreebies: free stuff near you on the phone, from Trash Nothing's public API, with a toast when something new
is listed.

Pages: 0 Freebies (the list), 1 Settings (both tabs), 2 Item (opened by choosing a row; Circle goes back to the list).
Texts: 0 the status line over the list, 1 the item's title, 2 its description, 3 the distance setting, 4 the item's
"how far, how long ago" line, 5 the ZIP code, 6 the alerts setting, 7 the alert words, 8 which photo, 9 the API key
(Set / Not set). Ints: 2 = 1 while the list has another page. The Item page's photo is the picture slot PHOTO, which
app.c repaints. List icons: 1 = listed since you last looked, 2 = seen before."""
import os, sys
# FruitBasket's layout tools: from the clone the Makefile names (FRUITBASKET), by default next to this folder
sys.path.insert(0, os.path.join(os.environ.get('FRUITBASKET') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'FruitBasket'), 'sdk', 'layout'))
from phonekit import App, look
from phonekit.look import pt
from phonekit.ui import *

ICON = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'icon.png')   # our own drawing: make_icon.py
TABS = [('Freebies', 'home'), ('Settings', 'sliders')]
app = App(name='FruitFreebies', slug='freebies', glyph='APP_ICON_MAP_SMALL', icon=ICON, version='0.1.2', author='rigid94',
          description='Free stuff near you from Trash Nothing, with alerts for new listings',
          parents={2: 0}, **look.app_args(len(TABS)))

def gift(color):
    """A list icon: a wrapped box with a bow."""
    from PIL import Image, ImageDraw
    S = 256; im = Image.new('RGBA', (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im); w = (255, 255, 255, 255)
    d.rounded_rectangle((40, 112, 216, 226), 16, fill=color)           # the box
    d.rounded_rectangle((28, 78, 228, 124), 14, fill=color)            # its lid
    d.rectangle((116, 78, 140, 226), fill=w)                            # the ribbon
    d.ellipse((74, 34, 130, 84), outline=w, width=14); d.ellipse((126, 34, 182, 84), outline=w, width=14)   # the bow
    return im
def blank():
    """What the Item page shows until a photo arrives: the dark backdrop with a gray box."""
    from PIL import Image
    im = Image.new('RGBA', (256, 256), (24, 26, 32, 255)); g = gift((70, 72, 80, 255)).resize((120, 120))
    im.alpha_composite(g, (68, 68)); return im

PHOTO = app.picture(blank(), 256, slot='PHOTO')
ICON_NEW = app.picture(gift((255, 149, 0, 255)), 128)
ICON_SEEN = app.picture(gift((110, 112, 120, 255)), 128)

look.use(app, {0: 'Freebies', 1: 'Settings', 2: 'Item'}, TABS)
X = pt(15)

@app.screen
def freebies():
    status = label('TXT_Status', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(14), X, pt(8))), color=look.GRAY, size=pt(15), binding=bind_text(TEXT(0)), wrap=True)
    actions = look.group('Actions', [
        look.cell('ROW_Refresh', 'Refresh', text_color=look.LINK, ev='FB_REFRESH'),
        look.cell('ROW_Search', 'Search', text_color=look.LINK, ev='FB_SEARCH'),
        look.cell('ROW_More', 'More results', text_color=look.LINK, ev='FB_MORE', enabled=(INT(2), 1), sep=False)])
    items = list_view('LIST_Items', rows=24, icons=[ICON_NEW, ICON_SEEN], empty='Nothing listed yet')
    return stack('STACK_Freebies', [status, actions, look.section('TXT_Near', 'Free near you'), items], LP(), padding=0)

@app.page(1)
def settings():
    place = look.group('Place', [
        look.cell('ROW_Zip', 'ZIP code', value_binding=bind_text(TEXT(5)), ev='FB_ZIP'),
        look.cell('ROW_Radius', 'Distance', value_binding=bind_text(TEXT(3)), ev='FB_RADIUS', adjust=True, sep=False)])
    alerts = look.group('Alerts', [
        look.cell('ROW_Alerts', 'New listings', value_binding=bind_text(TEXT(6)), ev='FB_ALERTS', adjust=True),
        look.cell('ROW_Words', 'Only with words', value_binding=bind_text(TEXT(7)), ev='FB_WORDS', sep=False)])
    key = look.group('Key', [
        look.cell('ROW_Key', 'API key', value_binding=bind_text(TEXT(9)), ev='FB_KEY'),
        look.cell('ROW_KeyPage', 'Get a key (opens the browser)', text_color=look.LINK, ev='FB_KEYPAGE', sep=False)])
    note = label('TXT_Note', 'Listings come from Trash Nothing through its public API, which needs a free API key: make one on '
                 'trashnothing.com/app/developer and type it here, or put it in the file key.txt in the app\'s folder on the console. '
                 'Alerts show as a toast while you play. Left and Right change Distance and New listings.',
                 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(16), X, pt(16))), color=look.GRAY, size=pt(13), wrap=True)
    return stack('STACK_Settings', [look.section('TXT_Place', 'Where'), place, look.section('TXT_Alerts', 'Alerts'), alerts,
                                    look.section('TXT_Key', 'Trash Nothing'), key, note], LP(), padding=0)

@app.page(2)
def item():
    photo = image('IMG_Photo', PHOTO, LP(pt(240), pt(240), ha='HALIGN_CENTER', m=(0, pt(12), 0, 0)), color='COLOR_PURE_WHITE')
    title = label('TXT_Title', ' ', 'WIDGET_HEADER_TEXT', LP(m=(X, pt(12), X, pt(2))), color=look.INK, size=pt(18), binding=bind_text(TEXT(1)), wrap=True)
    meta = label('TXT_Meta', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(X, 0, X, pt(10))), color=look.GRAY, size=pt(14), binding=bind_text(TEXT(4)), ellipsis=True, fit=True)
    actions = look.group('ItemActions', [
        look.cell('ROW_Open', 'Open the listing (browser)', text_color=look.LINK, ev='FB_OPEN'),
        look.cell('ROW_Photo', 'Next photo', value_binding=bind_text(TEXT(8)), text_color=look.LINK, ev='FB_PHOTO', sep=False)])
    body = label('TXT_Body', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(12), X, pt(16))), color=look.GRAY, size=pt(14), binding=bind_text(TEXT(2)), wrap=True)
    return stack('STACK_Item', [photo, title, meta, actions, body], LP(), padding=0)

if __name__ == '__main__': app.main()
