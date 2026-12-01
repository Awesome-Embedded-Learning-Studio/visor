"""Regenerate the original, minimal outline fixtures with Python fontTools."""

from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.pens.ttGlyphPen import TTGlyphPen


def rectangle(left, bottom, right, top):
    return [(left, bottom), (left, top), (right, top), (right, bottom)]


def make_font(filename, glyphs, *, ttf, weight=400, ascent=800, descent=200):
    family = Path(filename).stem
    builder = FontBuilder(1000, isTTF=ttf)
    outlines = {}
    metrics = {}
    for name, (_, advance, contours) in glyphs.items():
        pen = TTGlyphPen(None) if ttf else T2CharStringPen(advance, None)
        for first, *rest in contours:
            pen.moveTo(first)
            for point in rest:
                pen.lineTo(point)
            pen.closePath()
        outlines[name] = pen.glyph() if ttf else pen.getCharString()
        left = min((x for contour in contours for x, _ in contour), default=0)
        metrics[name] = (advance, left)

    builder.setupGlyphOrder(list(glyphs))
    builder.setupCharacterMap({code: name for name, (code, _, _) in glyphs.items() if code})
    builder.setupNameTable({"familyName": family, "styleName": "Regular", "psName": family})
    if ttf:
        builder.setupGlyf(outlines)
    else:
        builder.setupCFF(family, {"FullName": family, "FamilyName": family}, outlines, {})
    builder.setupHorizontalMetrics(metrics)
    builder.setupHorizontalHeader(ascent=ascent, descent=-descent)
    builder.setupOS2(sTypoAscender=ascent, sTypoDescender=-descent,
                     usWinAscent=ascent, usWinDescent=descent, usWeightClass=weight)
    builder.setupPost()
    builder.setupHead(created=0, modified=0)
    builder.font.recalcTimestamp = False
    builder.save(Path(__file__).with_name(filename))


latin = {
    ".notdef": (None, 500, []),
    "space": (0x20, 250, []),
    "A": (0x41, 620, [[(-60, 0), (260, 720), (560, 0), (400, 0), (260, 440), (90, 0)],
                      rectangle(125, 150, 378, 230)]),
}
make_font("visor-test-latin.ttf", latin, ttf=True)
make_font("visor-test-latin-bold.ttf", latin | {"A": (0x41, 790, latin["A"][2])},
          ttf=True, weight=700)

make_font(
    "visor-test-cjk.otf",
    {
        ".notdef": (None, 500, []),
        "uni4E2D": (0x4E2D, 1000, [rectangle(100, 120, 200, 560),
                                    rectangle(800, 120, 900, 560),
                                    rectangle(200, 470, 800, 560),
                                    rectangle(200, 120, 800, 210),
                                    rectangle(455, -100, 545, 735)]),
        "uni6587": (0x6587, 1000, [rectangle(110, 505, 890, 595),
                                    [(435, 745), (532, 775), (606, 595), (500, 595)],
                                    [(225, 455), (322, 505), (505, 234), (908, 34),
                                     (865, -73), (435, 144)],
                                    [(653, 506), (756, 453), (574, 176), (143, -73),
                                     (87, 23), (490, 245)]]),
    },
    ttf=False,
    ascent=880,
    descent=220,
)
