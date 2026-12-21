#!/usr/bin/env python3
"""Draws resources/fonts/noto-cjk.bin: Noto fonts as 1-bit bitmaps.

The CFA835 shows Chinese and Japanese text as pixels (cfa635/cjk-font.h).
This script draws every character the app can show, 16 and 32 px high, for
four regions, each in its own forms:

    hk  Hong Kong   Big5-HKSCS  Noto Sans CJK HK
    tc  Taiwan      Big5        Noto Sans CJK TC
    sc  China       GB 2312     Noto Sans CJK SC
    jp  Japan       JIS X 0208  Noto Sans CJK JP

Each region has the characters of its character set, drawn with Noto Sans
CJK Medium at 16 px and Noto Sans Mono CJK Bold at 32 px, and the Latin,
Greek and Cyrillic letters and digits (with ASCII and the Latin
punctuation), drawn with Noto Sans Mono Bold at both sizes. Symbols and
punctuation in the region's character set (the middle dot, dashes, quotes,
the ellipsis) come from its CJK font, in its forms. The app ships these
bitmaps, not the fonts.

The fonts (SIL Open Font License 1.1), all in one directory:

    https://github.com/notofonts/noto-cjk
        Sans/OTF/<language>/NotoSansCJK{hk,tc,sc,jp}-Medium.otf
        Sans/Mono/NotoSansMonoCJK{hk,tc,sc,jp}-Bold.otf
    https://github.com/notofonts/notofonts.github.io
        fonts/NotoSansMono/hinted/ttf/NotoSansMono-Bold.ttf

Run from the repository root, and commit the result:

    python3 -m venv /tmp/font-venv
    /tmp/font-venv/bin/pip install pillow==13.0.0 fonttools==4.60.1
    /tmp/font-venv/bin/python tools/make-cjk-font.py <font-directory>

The file, all numbers little-endian:

    0   "LCDNCJK1"
    8   u32 small_count, u32 large_count: bitmaps in each pool
    16  u32 entry count for each region, in the order hk, tc, sc, jp
    32  small pool: small_count bitmaps of 16 rows of 2 bytes
        large pool: large_count bitmaps of 32 rows of 4 bytes
        small widths: small_count bytes, each 0-16
        large widths: large_count bytes, each 0-32
        each region's entries, by code point: u32 code point,
        u16 small bitmap, u16 large bitmap

A bitmap's rows are most significant bit first, 1 for ink, and its width is
the character's advance in its font, rounded to a pixel: 16 or 32 for CJK,
10 or 19 for Noto Sans Mono. Only the bitmap's first `width` columns are
drawn. Bitmaps (with their widths) that are the same in several regions are
stored once.
"""

import struct
import sys
import unicodedata

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

OUTPUT = "resources/fonts/noto-cjk.bin"
SMALL = 16
LARGE = 32
# Codec, lead bytes and trail bytes of each region's character set.
REGIONS = [
    ("hk", "big5hkscs", range(0x81, 0xFF), range(0x40, 0xFF)),
    ("tc", "big5", range(0xA1, 0xFA), range(0x40, 0xFF)),
    ("sc", "gb2312", range(0xA1, 0xF8), range(0xA1, 0xFF)),
    ("jp", "euc_jp", range(0xA1, 0xF5), range(0xA1, 0xFF)),
]
# From Noto Sans Mono, where it has them.
LATIN = [
    *range(0x20, 0x7F),  # ASCII
    *range(0xA0, 0x250),  # Latin-1, Latin Extended-A and -B
    *range(0x370, 0x400),  # Greek
    *range(0x400, 0x500),  # Cyrillic
    *range(0x1E00, 0x1F00),  # Latin Extended Additional (Vietnamese)
    *range(0x2010, 0x2028),  # dashes, quotes, bullet, ellipsis
    *range(0x2030, 0x203B),  # per mille, primes, angle quotes
    0x20AC,  # euro
    0x2122,  # trade mark
]


def from_latin_font(code_point, region_set):
    """ASCII, letters and digits; and other Latin characters the region's set
    lacks."""
    if code_point < 0x80:
        return True
    category = unicodedata.category(chr(code_point))
    return category[0] in "LN" or code_point not in region_set


def region_characters(codec, lead, trail):
    """The characters of a double-byte character set."""
    found = set()
    for first in lead:
        for second in trail:
            try:
                text = bytes([first, second]).decode(codec)
            except UnicodeDecodeError:
                continue
            # The ideographic space (U+3000) isn't printable to Python, but
            # it's in every set and in titles.
            if len(text) == 1 and (text.isprintable() or text == "\u3000"):
                found.add(ord(text))
    return found


def draw(font, size, code_point):
    """A size x size bitmap, rows of size / 8 bytes, the baseline at 0.88 em,
    and the advance width in pixels."""
    image = Image.new("1", (size, size), 0)
    painter = ImageDraw.Draw(image)
    painter.fontmode = "1"
    painter.text((0, round(size * 0.88)), chr(code_point), font=font, fill=1,
                 anchor="ls")
    width = min(size, round(font.getlength(chr(code_point))))
    # Mode "1": rows packed MSB first, as wanted.
    return image.tobytes(), width


class Pool:
    def __init__(self):
        self.glyphs = []  # (bitmap, width)
        self.index = {}

    def add(self, glyph):
        if glyph not in self.index:
            self.index[glyph] = len(self.glyphs)
            self.glyphs.append(glyph)
        return self.index[glyph]


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    fonts = sys.argv[1]
    small, large = Pool(), Pool()
    regions = []
    latin = f"{fonts}/NotoSansMono-Bold.ttf"
    latin_cmap = TTFont(latin).getBestCmap()
    latin_fonts = (ImageFont.truetype(latin, SMALL),
                   ImageFont.truetype(latin, LARGE))
    for key, codec, lead, trail in REGIONS:
        medium = f"{fonts}/NotoSansCJK{key}-Medium.otf"
        mono_bold = f"{fonts}/NotoSansMonoCJK{key}-Bold.otf"
        medium_cmap = TTFont(medium).getBestCmap()
        mono_cmap = TTFont(mono_bold).getBestCmap()
        cjk_fonts = (ImageFont.truetype(medium, SMALL),
                     ImageFont.truetype(mono_bold, LARGE))
        region_set = region_characters(codec, lead, trail)
        code_points = {c for c in region_set
                       if c in medium_cmap and c in mono_cmap}
        code_points |= {c for c in LATIN if c in latin_cmap}
        entries = []
        for code_point in sorted(code_points):
            fonts_used = (latin_fonts if code_point in latin_cmap and
                          from_latin_font(code_point, region_set)
                          else cjk_fonts)
            entries.append((code_point,
                            small.add(draw(fonts_used[0], SMALL, code_point)),
                            large.add(draw(fonts_used[1], LARGE, code_point))))
        regions.append(entries)
        print(f"{key}: {len(entries)} characters")
    if max(len(small.glyphs), len(large.glyphs)) > 0xFFFF:
        raise SystemExit("too many bitmaps for 16-bit indices")
    with open(OUTPUT, "wb") as out:
        out.write(b"LCDNCJK1")
        out.write(struct.pack("<II", len(small.glyphs), len(large.glyphs)))
        out.write(struct.pack("<4I", *(len(entries) for entries in regions)))
        for pool in (small, large):
            out.write(b"".join(bitmap for bitmap, _ in pool.glyphs))
        for pool in (small, large):
            out.write(bytes(width for _, width in pool.glyphs))
        for entries in regions:
            for entry in entries:
                out.write(struct.pack("<IHH", *entry))
    print(f"{OUTPUT}: {len(small.glyphs)} small and {len(large.glyphs)} "
          "large bitmaps")


if __name__ == "__main__":
    main()
