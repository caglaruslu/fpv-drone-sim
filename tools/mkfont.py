#!/usr/bin/env python3
"""Render the HUD font atlas (font.bin, 512x512, 8-bit alpha). Run on the console: python3 tools/mkfont.py
Layout: big glyphs 12x24 (21 per row) from y=0, small glyphs 8x16 (32 per row) from y=128,
huge glyphs 24x48 (21 per row) from y=256 (titles: big text at 2x is drawn with these, so it stays sharp),
giant digits 0-9 48x96 (5 per row) at x=256, y=0 (the race countdown).
Glyph 95 of the big set (char 127) is a solid block used for rectangles."""
from PIL import Image, ImageDraw, ImageFont
F = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"
img = Image.new("L", (512, 512), 0)
d = ImageDraw.Draw(img)
big, small, huge, giant = (ImageFont.truetype(F, s) for s in (20, 13, 40, 80))
for g in range(95):
    ch = chr(32 + g)
    d.text(((g % 21) * 12, (g // 21) * 24), ch, font=big, fill=255)
    d.text(((g % 32) * 8, 128 + (g // 32) * 16), ch, font=small, fill=255)
    d.text(((g % 21) * 24, 256 + (g // 21) * 48), ch, font=huge, fill=255)
for g in range(10):
    d.text((256 + (g % 5) * 48, (g // 5) * 96), str(g), font=giant, fill=255)
d.rectangle([(95 % 21) * 12, (95 // 21) * 24, (95 % 21) * 12 + 11, (95 // 21) * 24 + 23], fill=255)
open("font.bin", "wb").write(img.tobytes())
img.save("/tmp/font_preview.png")
print("font.bin written")
