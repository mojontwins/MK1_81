#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Map to rooms in RLE53: an index of 16 bit offsets, then nnnttttt runs.
Same format as rle53map_sp.exe size=W,H scrsize=8,ROOM_H, but for rooms with only
tile 0: that program saves offset 0 and no data, which the engine does not support.

  map81.py mapa.map|mapa.txt map.bin W,H ROOM_H [fixmappy]

.map  Raw, one byte per tile (Mappy). fixmappy subtracts 1 from every tile but 0.
.txt  One character per tile: 0-9, A-V for 0 to 31. Spaces, | and - are ignored,
      so rooms can be separated. ; is a comment.
"""
import sys

ROOM_W = 8


def die(s):
	sys.exit("map81: " + s)


if len(sys.argv) < 5: sys.exit(__doc__)
src, dst = sys.argv[1:3]
mw, mh = map(int, sys.argv[3].split(","))
rh = int(sys.argv[4])
if not 6 <= rh <= 16: die("ROOM_H should be 6 to 16")

if src.lower().endswith(".txt"):
	d = [int(c, 32) if c.upper() <= "V" else die("bad tile '%s'" % c)
		for l in open(src) for c in l.split(";")[0] if c.isalnum()]
else:
	d = list(open(src, "rb").read())
	if "fixmappy" in sys.argv: d = [t - 1 if t else 0 for t in d]

w = mw * ROOM_W
if len(d) != w * mh * rh: die("%s has %d tiles, expected %d (%d x %d)" % (src, len(d), w * mh * rh, w, mh * rh))
if max(d) > 31: die("tile %d at %d, %d: RLE53 only has 32 tiles" % (max(d), d.index(max(d)) % w, d.index(max(d)) // w))

index, data, seen = [], b"", {}
for n in range(mw * mh):
	x0, y0 = n % mw * ROOM_W, n // mw * rh
	room = [d[(y0 + y) * w + x0 + x] for y in range(rh) for x in range(ROOM_W)]
	out, i = bytearray(), 0
	while i < len(room):
		j = i + 1
		while j < len(room) and j - i < 8 and room[j] == room[i]: j += 1
		out.append(room[i] | (j - i - 1) << 5)
		i = j
	out = bytes(out)
	if out not in seen:
		seen[out] = 2 * mw * mh + len(data)
		data += out
	index.append(seen[out])

open(dst, "wb").write(b"".join(bytes([o & 255, o >> 8]) for o in index) + data)
print("%s: %d rooms, %d bytes" % (dst, mw * mh, len(index) * 2 + len(data)))
