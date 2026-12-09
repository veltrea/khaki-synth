#!/usr/bin/env python3
"""Draws the Sounds > Instruments tile (270 x 110) into skins/browser_images/soundsmode.png.
build.py copies skins/ into the plugin's "Plugin Skins" folder."""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "skins", "browser_images", "soundsmode.png")
BOLD = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"

img = Image.new("RGB", (270, 110), (205, 201, 140))          # the pages' background colour
d = ImageDraw.Draw(img)
d.rounded_rectangle((8, 8, 261, 101), radius=8, fill=(17, 39, 45))
d.text((22, 20), "Khaki Synth", font=ImageFont.truetype(BOLD, 30), fill=(240, 236, 200))
d.text((23, 60), "Virtual Analog", font=ImageFont.truetype(BOLD, 15), fill=(90, 178, 186))
d.rectangle((168, 62, 250, 80), fill=(200, 28, 30))
d.text((175, 64), ".sy1 patches", font=ImageFont.truetype(BOLD, 12), fill=(255, 255, 255))
os.makedirs(os.path.dirname(OUT), exist_ok=True)
img.save(OUT)
print(OUT)
