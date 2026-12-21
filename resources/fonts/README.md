# Fonts

`noto-cjk.bin` holds the characters the app draws as pixels on a CFA835:
Chinese and Japanese in each region's forms (Hong Kong, Taiwan, mainland
China, Japan), and Latin, Greek and Cyrillic, 16 and 32 px high, as 1-bit
bitmaps. `tools/make-cjk-font.py` draws it from these fonts, and says how;
the app ships the bitmaps, not the fonts. Regenerate it, don't edit it.

| Font | Version | Copyright | Used for |
| --- | --- | --- | --- |
| Noto Sans CJK HK, TC, SC, JP Medium | 2.004 | © 2014-2021 Adobe (http://www.adobe.com/), with Reserved Font Name "Source" | CJK, 16 px |
| Noto Sans Mono CJK HK, TC, SC, JP Bold | 2.004 | © 2014-2021 Adobe (http://www.adobe.com/), with Reserved Font Name "Source" | CJK, 32 px |
| Noto Sans Mono Bold | 2.015 | Copyright 2022 The Noto Project Authors (https://github.com/notofonts/latin-greek-cyrillic) | Latin, Greek, Cyrillic |

The CJK fonts are from https://github.com/notofonts/noto-cjk, Noto Sans Mono
from https://github.com/notofonts/notofonts.github.io. All are licensed
under the SIL Open Font License 1.1 ([LICENSE-OFL-1.1.txt](LICENSE-OFL-1.1.txt)),
and so are the bitmaps drawn from them.
