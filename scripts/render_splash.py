#!/usr/bin/env python3
"""Render the generic 240x320 boot splash from the in-game creature gallery.

Uses only the project's own artwork (previews/creatures-gallery.png), so the
public sources contain no personal photos. Requires Pillow and macOS fonts.
Then run scripts/encode_splash.py to regenerate src/Splash.h.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parents[1]
gallery = Image.open(root / 'previews/creatures-gallery.png').convert('RGB')
out = root / 'assets/splash/splash-240x320.png'

W, H = 240, 320
BG = (40, 120, 116)      # teal of the app icon
CREAM = (244, 241, 234)  # app background
INK = (36, 44, 62)
SUN = (246, 196, 92)

img = Image.new('RGB', (W, H), BG)
d = ImageDraw.Draw(img)

def font(path, size, index=0):
    return ImageFont.truetype(path, size, index=index)

title = font('/System/Library/Fonts/Supplemental/Arial Rounded Bold.ttf', 34)
sub = font('/System/Library/Fonts/Avenir Next.ttc', 17, index=5)

def centered(text, y, f, fill):
    w = d.textlength(text, font=f)
    d.text(((W - w) / 2, y), text, font=f, fill=fill)

centered('Tamagotchi', 10, title, CREAM)
centered('fatto in casa', 48, sub, SUN)

# 9 of the 10 species: crop the scene around each creature (tile 240x350).
tiles = [(c, r) for r in range(2) for c in range(5)][:9]
size, gap, top = 70, 8, 80
left = (W - (3 * size + 2 * gap)) // 2
mask = Image.new('L', (size, size), 0)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), radius=12, fill=255)
for i, (c, r) in enumerate(tiles):
    x0, y0 = c * 240, r * 350
    crop = gallery.crop((x0 + 62, y0 + 72, x0 + 178, y0 + 188)).resize((size, size), Image.LANCZOS)
    x = left + (i % 3) * (size + gap)
    y = top + (i // 3) * (size + gap)
    d.rounded_rectangle((x - 2, y - 2, x + size + 1, y + size + 1), radius=14, fill=CREAM)
    img.paste(crop, (x, y), mask)

# Bottom 11 px stay free: the Info screen draws the version caption there.
out.parent.mkdir(parents=True, exist_ok=True)
img.save(out)
print(f'Saved {out.relative_to(root)}')
