# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""ULT81 packer, shared by rooms81.py and scr81.py. See docs/ult81.md"""


class Bits:
	def __init__(self):
		self.b = []

	def put(self, v, n):
		self.b += [v >> i & 1 for i in range(n - 1, -1, -1)]

	def gamma(self, n):
		"""Interlaced Elias gamma: 0 and a bit for each bit below the first, then 1"""
		for i in range(n.bit_length() - 2, -1, -1):
			self.b += [0, n >> i & 1]
		self.b.append(1)

	def bytes(self):
		b = self.b + [0] * (-len(self.b) % 8)
		return bytes(int("".join(map(str, b[i:i + 8])), 2) for i in range(0, len(b), 8))


class Reader:
	def __init__(self, d):
		self.b, self.p = [v >> i & 1 for v in d for i in range(7, -1, -1)], 0

	def get(self, n):
		v = 0
		for _ in range(n):
			v = v * 2 + self.b[self.p]
			self.p += 1
		return v

	def gamma(self):
		n = 1
		while not self.get(1): n = n * 2 + self.get(1)
		return n


LIT, LEFT, UP = 0, 1, 2
glen = lambda n: 2 * n.bit_length() - 1


def pack(o, cells, width, bits, zero_row):
	"""Adds the cheapest encoding of cells to o. The cell before the first is 0.
	zero_row: there is also a row of 0 above, for copies"""
	n = len(cells)

	def above(p):
		return cells[p - width] if p >= width else 0 if zero_row else None

	cost = [None] * n + [[0] * 3]
	pick = [None] * n
	for i in range(n - 1, -1, -1):
		best = {LIT: (1 + bits + cost[i + 1][LIT], 1)}
		for k in LEFT, UP:
			l = 0
			while i + l < n and l < 255:
				v = above(i + l) if k == UP else cells[i + l - 1] if i + l else 0
				if v != cells[i + l]: break
				l += 1
				c = glen(l) + cost[i + l][k]
				if k not in best or c < best[k][0]: best[k] = (c, l)
		cost[i], pick[i] = [], []
		for last in LIT, LEFT, UP:
			# After a copy, the other kind of copy needs one bit less
			c = min((best[k][0] + (0 if k == LIT else 2 if last == LIT else 1), k) for k in best if k == LIT or k != last)
			cost[i].append(c[0])
			pick[i].append((c[1], best[c[1]][1]))
	i, last = 0, LIT
	while i < n:
		k, l = pick[i][last]
		if k == LIT:
			o.put(1, 1)
			o.put(cells[i], bits)
		else:
			o.put(0, 1)
			if last == LIT: o.put(k == UP, 1)
			o.gamma(l)
		i, last = i + l, k


def unpack(r, n, width, bits, zero_row):
	"""Model of the decoder in ult81.h"""
	out, last = [], LIT
	while len(out) < n:
		if r.get(1):
			out.append(r.get(bits))
			last = LIT
			continue
		k = (UP if r.get(1) else LEFT) if last == LIT else UP if last == LEFT else LEFT
		for _ in range(r.gamma()):
			if k == LEFT: out.append(out[-1] if out else 0)
			elif len(out) >= width: out.append(out[-width])
			else:
				assert zero_row
				out.append(0)
		last = k
	return out
