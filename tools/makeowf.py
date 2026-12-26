#!/usr/bin/env python3
"""A theme's font: makeowf.py <font.ttf> <size> <out.owf> [index in a .ttc] [digits]"""
import struct, sys
from PIL import Image, ImageDraw, ImageFont

SPANS = [(0xA0, 0xFF), (0x400, 0x45F), (0x490, 0x491), (0x2010, 0x2015), (0x2018, 0x201E), (0x2026, 0x2026), (0x2116, 0x2116)]


def main(path, size, out, index=0, digits=False):
    f = ImageFont.truetype(path, size, index=index)
    base, down = f.getmetrics()
    h = base + down
    bits, glyphs = bytearray(), []
    codes = list(range(32, 127)) + ([] if digits else [c for a, b in SPANS for c in range(a, b + 1)])
    for c in codes:
        ch = chr(c)
        if digits and ch not in "0123456789:,.+-% ":
            glyphs.append((0, 0, 0, 0))
            continue
        l, _, r, _ = f.getbbox(ch, anchor="ls")
        w = max(0, r - l)
        glyphs.append((len(bits), w, round(f.getlength(ch)), l))
        if w:
            im = Image.new("L", (w, h))
            ImageDraw.Draw(im).text((-l, base), ch, font=f, fill=255, anchor="ls")
            px = list(im.tobytes()) + [0]
            for i in range(0, w * h, 2):
                bits.append(px[i] >> 4 << 4 | px[i + 1] >> 4)
    cap = -f.getbbox("H", anchor="ls")[1]
    head = b"OWF1" + bytes([h, base, cap, 0 if digits else len(SPANS)]) + bytes(4)
    blob = head + b"".join(struct.pack("<IBBbx", *g) for g in glyphs) + bytes(bits)
    open(out, "wb").write(blob)
    print(out, len(blob), "bytes, height", h, "capitals", cap)


a = sys.argv[1:]
main(a[0], int(a[1]), a[2], int(a[3]) if len(a) > 3 else 0, "digits" in a[4:])
