#!/usr/bin/env python3
"""Build a TrueType font whose 'a' outline is 8192 by 1023 font units.

At units-per-em 1024 and a pixel size of 1024 (the size the text source passes
to FT_Set_Pixel_Sizes), FreeType 2.13 renders that outline as an 8192 by 1023
bitmap. The family name is the string a scene stores in font.face.
"""

import sys

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

FAMILY = "ObsWideGlyph"
UPM = 1024
GLYPH_WIDTH = 8192
GLYPH_HEIGHT = 1023


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit(f"usage: {sys.argv[0]} OUTPUT.ttf")

    pen = TTGlyphPen(None)
    pen.moveTo((0, 0))
    pen.lineTo((GLYPH_WIDTH, 0))
    pen.lineTo((GLYPH_WIDTH, GLYPH_HEIGHT))
    pen.lineTo((0, GLYPH_HEIGHT))
    pen.closePath()
    glyph = pen.glyph()

    empty = TTGlyphPen(None)
    notdef = empty.glyph()

    fb = FontBuilder(UPM, isTTF=True)
    fb.setupGlyphOrder([".notdef", "a"])
    fb.setupCharacterMap({ord("a"): "a"})
    fb.setupGlyf({".notdef": notdef, "a": glyph})
    fb.setupHorizontalMetrics({".notdef": (GLYPH_WIDTH, 0), "a": (GLYPH_WIDTH, 0)})
    fb.setupHorizontalHeader(ascent=GLYPH_HEIGHT, descent=0)
    fb.setupNameTable({"familyName": FAMILY, "styleName": "Regular"})
    fb.setupOS2()
    fb.setupPost()
    fb.save(sys.argv[1])


if __name__ == "__main__":
    main()
