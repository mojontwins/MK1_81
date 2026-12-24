#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Tiles or sprites (4x4 characters each) to 16 character codes per tile.

  ts81.py in.txt out.bin
  ts81.py in.png out.bin [rom=zx81.rom]

.txt  Rows of 8 hex digits (4 characters), 4 rows per tile. Tiles may sit side by
      side separated by spaces, with an empty line between strips. ; is a comment.
.png  Width and height multiple of 32. Every 8x8 cell must be a ZX81 character.
      Without a ROM only the block graphics are known. Black pixels are ink.
"""
import re, struct, sys, zlib


def die(s):
	sys.exit("ts81: " + s)


def read_txt(fn):
	tiles, strip = [], []

	def flush():
		if not strip: return
		if len(strip) % 4: die("line %d: a strip of tiles needs 4 rows" % ln)
		for r in range(0, len(strip), 4):
			rows = strip[r:r + 4]
			if len(set(map(len, rows))) > 1: die("line %d: rows of different width" % ln)
			for t in range(len(rows[0])):
				tiles.append(b"".join(bytes.fromhex(row[t]) for row in rows))
		strip.clear()

	ln = 0
	for ln, line in enumerate(open(fn, encoding="latin1"), 1):
		w = line.split(";")[0].split()
		if not w:
			flush()
			continue
		if not all(re.fullmatch("[0-9A-Fa-f]{8}", x) for x in w): die("line %d: expected groups of 8 hex digits" % ln)
		strip.append(w)
	flush()
	return tiles


def read_png(fn):
	"""Returns width, height and a list of rows of 0 / 1 (1 = dark)"""
	d = open(fn, "rb").read()
	if d[:8] != b"\x89PNG\r\n\x1a\n": die(fn + " is not a PNG")
	p, idat, pal = 8, b"", None
	while p < len(d):
		n, t = struct.unpack(">I4s", d[p:p + 8])
		c = d[p + 8:p + 8 + n]
		p += n + 12
		if t == b"IHDR": w, h, bits, col, _, _, lace = struct.unpack(">IIBBBBB", c)
		elif t == b"PLTE": pal = c
		elif t == b"IDAT": idat += c
	if lace: die("interlaced PNGs are not supported")
	if bits > 8: die("16 bit PNGs are not supported")
	ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[col]
	bpp = max(1, ch * bits // 8)
	stride = (w * ch * bits + 7) // 8
	raw, prev, out, p = zlib.decompress(idat), bytearray(stride), [], 0
	for _ in range(h):
		f, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
		p += 1 + stride
		for i in range(stride):
			a = line[i - bpp] if i >= bpp else 0
			b = prev[i]
			c = prev[i - bpp] if i >= bpp else 0
			if f == 1: line[i] = (line[i] + a) & 255
			elif f == 2: line[i] = (line[i] + b) & 255
			elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
			elif f == 4:
				q = a + b - c
				pa, pb, pc = abs(q - a), abs(q - b), abs(q - c)
				line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
		prev = line
		row = []
		for x in range(w):
			if bits == 8: v = line[x * ch:x * ch + ch]
			else: v = [line[x * bits // 8] >> (8 - bits - x * bits % 8) & ((1 << bits) - 1)]
			if col == 3: lum = sum(pal[v[0] * 3:v[0] * 3 + 3]) / 3
			elif col in (0, 4): lum = v[0] * 255 / ((1 << bits) - 1)
			else: lum = sum(v[:3]) / 3
			row.append(1 if lum < 128 else 0)
		out.append(row)
	return w, h, out


def charset(rom):
	"""8 bytes of pixels -> code"""
	cs = {}
	for c in range(11):
		g = [0] * 8
		if c < 8:
			for y in range(8):
				q = c & 3 if y < 4 else c >> 2 & 1
				g[y] = (0xF0 if q & 1 else 0) | (0x0F if q & 2 else 0)
		else:
			for y in range(8):
				grey = 0xAA if y & 1 == 0 else 0x55
				g[y] = grey if c == 8 or (c == 9 and y >= 4) or (c == 10 and y < 4) else 0
		cs[bytes(g)] = c
	if rom:
		d = open(rom, "rb").read()
		if len(d) < 8192: die("the ROM should be 8K")
		cs = {}
		for c in range(63, -1, -1): cs[d[0x1E00 + c * 8:0x1E08 + c * 8]] = c
	for g, c in list(cs.items()): cs.setdefault(bytes(255 - b for b in g), c | 128)
	return cs


def png_tiles(fn, rom):
	w, h, px = read_png(fn)
	if w % 32 or h % 32: die("%s is %dx%d, both should be multiples of 32" % (fn, w, h))
	cs, tiles = charset(rom), []
	for ty in range(0, h, 32):
		for tx in range(0, w, 32):
			t = bytearray()
			for cy in range(0, 32, 8):
				for cx in range(0, 32, 8):
					g = bytes(sum(px[ty + cy + y][tx + cx + x] << (7 - x) for x in range(8)) for y in range(8))
					if g not in cs:
						die("tile %d, character %d, %d (pixel %d, %d) is not a ZX81 character%s" % (
							len(tiles), cx // 8, cy // 8, tx + cx, ty + cy, "" if rom else ". Letters need rom="))
					t.append(cs[g])
			tiles.append(bytes(t))
	return tiles


if __name__ == "__main__":
	if len(sys.argv) < 3: sys.exit(__doc__)
	opt = dict(a.split("=", 1) for a in sys.argv[3:])
	src = sys.argv[1]
	tiles = png_tiles(src, opt.get("rom")) if src.lower().endswith(".png") else read_txt(src)
	for i, t in enumerate(tiles):
		for j, c in enumerate(t):
			if c & 0x40: die("tile %d, character %d, %d: $%02X would be executed, not drawn" % (i, j % 4, j // 4, c))
	open(sys.argv[2], "wb").write(b"".join(tiles))
	print("%s: %d tiles, %d bytes" % (sys.argv[2], len(tiles), len(tiles) * 16))
