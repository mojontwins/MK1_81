#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Full screen, 32x24 characters, packed. See docs/ult81.md

  scr81.py in.txt out.bin
  scr81.py in.png out.bin [rom=zx81.rom]

.txt  24 rows of 32 characters, as 64 hex digits. ; is a comment.
.png  256x192. Every 8x8 cell must be a ZX81 character. See ts81.py
"""
import re, sys
from ts81 import charset, read_png
from ult81 import Bits, Reader, pack, unpack


def die(s):
	sys.exit("scr81: " + s)


if len(sys.argv) < 3: sys.exit(__doc__)
src, dst = sys.argv[1:3]
opt = dict(a.split("=", 1) for a in sys.argv[3:])

if src.lower().endswith(".png"):
	w, h, px = read_png(src)
	if (w, h) != (256, 192): die("%s is %dx%d, should be 256x192" % (src, w, h))
	cs, d = charset(opt.get("rom")), []
	for y in range(0, 192, 8):
		for x in range(0, 256, 8):
			g = bytes(sum(px[y + j][x + i] << (7 - i) for i in range(8)) for j in range(8))
			if g not in cs: die("character %d, %d is not a ZX81 character%s" % (x // 8, y // 8, "" if "rom" in opt else ". Letters need rom="))
			d.append(cs[g])
else:
	d = [int(x, 16) for l in open(src) for x in re.findall("..", re.sub(r"\s", "", l.split(";")[0]))]
	if len(d) != 768: die("%s has %d characters, should be 768" % (src, len(d)))

for i, c in enumerate(d):
	if c & 0x40: die("character %d, %d: $%02X would be executed, not drawn" % (i % 32, i // 32, c))
cells = [c & 63 | c >> 1 & 64 for c in d]       # 7 bits: inverse, code
o = Bits()
pack(o, cells, 32, 7, False)
b = o.bytes()
if unpack(Reader(b), 768, 32, 7, False) != cells: die("internal error, it does not unpack")
open(dst, "wb").write(b)
print("%s: %d bytes" % (dst, len(b)))
