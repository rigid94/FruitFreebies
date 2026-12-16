#!/usr/bin/env python3
"""make_icon.py icon.png - draws FruitFreebies' home icon: an orange gift box with a leaf, on dark green. Our own
drawing (needs Pillow)."""
import sys
from PIL import Image, ImageDraw

def main(out):
    S = 1024; im = Image.new('RGBA', (S, S), (16, 44, 38, 255)); d = ImageDraw.Draw(im)
    orange, dark, white, leaf = (255, 149, 0, 255), (224, 120, 0, 255), (255, 255, 255, 255), (88, 200, 96, 255)
    d.rounded_rectangle((232, 470, 792, 850), 56, fill=orange)          # the box
    d.rounded_rectangle((192, 360, 832, 500), 48, fill=orange)          # its lid
    d.rectangle((232, 500, 792, 524), fill=dark)                        # the lid's shadow
    d.rectangle((476, 360, 548, 850), fill=white)                       # the ribbon
    d.ellipse((330, 214, 520, 372), outline=white, width=44); d.ellipse((504, 214, 694, 372), outline=white, width=44)   # the bow
    d.pieslice((560, 90, 820, 350), 180, 270, fill=leaf)                # a leaf, as on a fruit
    im.resize((512, 512), Image.LANCZOS).save(out)

if __name__ == '__main__': main(sys.argv[1] if len(sys.argv) > 1 else 'icon.png')
