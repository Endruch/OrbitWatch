import sys
from PIL import Image, ImageDraw, ImageFont
FONTS = [("f_small", "/System/Library/Fonts/Supplemental/Arial.ttf", 26, None),
         ("f_mid", "/System/Library/Fonts/Supplemental/Arial Bold.ttf", 36, None),
         ("f_tile", "/System/Library/Fonts/Supplemental/Arial Bold.ttf", 30, None),
         ("f_big", "/System/Library/Fonts/Supplemental/Arial Bold.ttf", 92, "0123456789 "),
         ("f_clock", "/System/Library/Fonts/Supplemental/DIN Condensed Bold.ttf", 190, "0123456789: "),
         ("f_dial", "/System/Library/Fonts/Supplemental/DIN Condensed Bold.ttf", 78, "0123456789: ")]
SPANS = [(0xA0, 0xFF), (0x400, 0x45F), (0x490, 0x491), (0x2010, 0x2015), (0x2018, 0x201E), (0x2026, 0x2026), (0x2116, 0x2116)]
out = ["#pragma once", "#include <stdint.h>",
       "struct Glyph { uint32_t at; uint8_t w, adv; int8_t dx; };",
       "struct Font { const uint8_t *bits; const Glyph *g; uint8_t first, last, h, base, cap, spans; };",
       "struct Span { uint16_t from, to, at; };"]
at, spans = 95, []
for a, b in SPANS:
    spans.append(f"{{{a},{b},{at}}}")
    at += b - a + 1
out.append("static const Span SPANS[] = {" + ",".join(spans) + "};")
for name, path, size, only in FONTS:
    f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics()
    h = asc + desc
    bits, glyphs = bytearray(), []
    for c in list(range(32, 127)) + [c for a, b in SPANS if not only for c in range(a, b + 1)]:
        ch = chr(c)
        if only and ch not in only:
            glyphs.append((len(bits), 0, 0, 0)); continue
        l, t, r, b = f.getbbox(ch, anchor="ls")
        adv = round(f.getlength(ch))
        w = max(0, r - l)
        if w:
            im = Image.new("L", (w, h)); ImageDraw.Draw(im).text((-l, asc), ch, font=f, fill=255, anchor="ls")
            px = list(im.get_flattened_data()) if hasattr(im, "get_flattened_data") else list(im.getdata())
            if len(px) % 2: px.append(0)
            at = len(bits)
            for i in range(0, len(px), 2): bits.append((px[i] >> 4) << 4 | (px[i + 1] >> 4))
            glyphs.append((at, w, adv, l))
        else:
            glyphs.append((len(bits), 0, adv, 0))
    out.append(f"static const uint8_t {name}_bits[] = {{" + ",".join(str(x) for x in bits) + "};")
    out.append(f"static const Glyph {name}_g[] = {{" + ",".join(f"{{{a},{w},{d},{x}}}" for a, w, d, x in glyphs) + "};")
    cap = -f.getbbox("8" if only else "H", anchor="ls")[1]
    out.append(f"static const Font {name} = {{{name}_bits, {name}_g, 32, 126, {h}, {asc}, {cap}, {0 if only else len(SPANS)}}};")
open(sys.argv[1], "w").write("\n".join(out) + "\n")
print("ok", sys.argv[1])
