#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Builds a small game for each engine option, plays it and checks what happens.

  Z88DK=/path tests/options.py zx81.rom [NAME...]

The games are left in demos/, to be played too. Needs tools/emu/zx81 (see
tests/run.sh). In every test, the room on screen must be exactly its tiles
with the sprites, bullets and counters over it: nothing may be left behind.
"""
import os, re, shutil, subprocess, sys, tempfile

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read_txt(fn):
	"""Tiles in a .txt, as utils/ts81.c reads them"""
	rows = [l.split(";")[0].split() for l in open(fn)]
	rows = [r for r in rows if r]
	return [b"".join(bytes.fromhex(rows[i + j][k]) for j in range(4)) for i in range(0, len(rows), 4) for k in range(len(rows[i]))]


if len(sys.argv) < 2: sys.exit(__doc__)
ROM, ONLY = sys.argv[1], sys.argv[2:]
STEP0 = 121                                 # Keys go one per step from this frame


class Game:
	def __init__(self, name, options="", off="", values={}, map="", size=(1, 1), enems="", tiles={}, beh={}, sprites=None, start=(1, 10), custom=None, script=None):
		self.name, self.values = name, dict(values)
		d = self.dir = tempfile.mkdtemp()
		shutil.copytree(TOP + "/src", d + "/src")
		c = open(d + "/src/dev/config.h").read()

		def one(pattern, to):
			nonlocal c
			c, n = re.subn(pattern, to, c, count=1, flags=re.M)
			assert n, (name, pattern)

		for o in options.split(): one(r"^(//)?#define %s\b" % o, "#define %s" % o)
		for o in off.split(): one(r"^#define %s\b" % o, "//#define %s" % o)
		v = {"MAP_W": size[0], "MAP_H": size[1], "SCR_INICIO": 0, "PLAYER_INI_X": start[0], "PLAYER_INI_Y": start[1]}
		v.update(values)
		for k, x in v.items(): one(r"^(//)?#define %s\s+\S+( \| \S+\))?" % k, "#define %s %s" % (k, x))
		b = re.search(r"(comportamiento_tiles \[\] = \{)(.*?)\}", c, re.S)
		t = [int(x) for x in b[2].split(",")]
		for k, x in beh.items(): t[k] = x
		c = c.replace(b[0], b[1] + ", ".join(str(x) for x in t) + "}")
		open(d + "/src/dev/config.h", "w").write(c)
		open(d + "/src/map/mapa.txt", "w").write(map)
		open(d + "/src/enems/enems.txt", "w").write(enems)

		def write(f, cells): open(f, "w").write("\n\n".join("\n".join(bytes(x[i:i + 4]).hex() for i in (0, 4, 8, 12)) for x in cells) + "\n")

		self.tiles = read_txt(TOP + "/src/gfx/tiles.txt")
		for k, x in tiles.items(): self.tiles[k] = bytes(x)
		write(d + "/src/gfx/tiles.txt", self.tiles)
		self.sprites = read_txt(TOP + "/src/gfx/sprites.txt")
		if sprites: self.sprites = sprites(self.sprites)
		write(d + "/src/gfx/sprites.txt", self.sprites)
		if custom:
			s = open(d + "/src/dev/custom.h").read()
			for a, b in custom.items():
				assert a in s
				s = s.replace(a, a + "\n" + b, 1)
			open(d + "/src/dev/custom.h", "w").write(s)
		if script: open(d + "/src/script/script.spt", "w").write(script)
		r = subprocess.run([d + "/src/comp.sh"], capture_output=True, text=True)
		bad = [l for l in (r.stdout + r.stderr).split("\n") if re.search("warning:|error|DOES NOT", l, re.I) and "ld.so" not in l]
		if r.returncode or bad: sys.exit("%s does not build:\n%s" % (name, "\n".join(bad) or r.stderr[-1500:]))
		self.free = int(re.search(r"(\d+)  free", r.stdout)[1])
		shutil.copy(d + "/src/game.p", TOP + "/demos/%s.p" % name)
		self.sym = {g[1].upper(): int(g[2][-4:], 16) for l in open(d + "/src/dev/game.map") if (g := re.match(r"(\w+)\s+=\s+([0-9A-F]{4,})", l))}

	def emu(self, keys, *more):
		f = str(400 + len(keys) * 8)
		return subprocess.run([TOP + "/tools/emu/zx81", ROM, self.dir + "/src/game.p", f, "-k", "120-126:M", "-from", str(STEP0), "-r", ",".join(keys) + ","] + list(more),
			capture_output=True, text=True).stdout

	def play(self, keys, *watch, opt=[]):
		"""What there is in each step, before the keys of that step"""
		if len(watch) > 12:                     # The emulator watches a few at a time
			return [a + b for a, b in zip(self.play(keys, *watch[:12], opt=opt), self.play(keys, *watch[12:], opt=opt))]
		a = []
		for w in watch:
			n, o = (w, 0) if isinstance(w, str) else w
			a += ["-t", "%x" % (self.sym["_" + n.upper()] + o)]
		out = self.emu(keys, "-m", "%x" % self.sym["_UPD_BEGIN"], *a, *opt)
		assert "IY changed" not in out
		return [tuple(int(v) & 255 for v in re.findall(r"=(\d+)", l)) for l in out.split("\n") if re.match(r"f\d+ ", l)][:len(keys)]

	def ram(self, keys, step, opt=[]):
		"""RAM just after drawing a step"""
		out = self.emu(keys, "-m", "%x" % self.sym["_UPD_END"], "-n", str(step + 1), "-d", "4000:16384", *opt)
		h = "".join(l for l in out.split("\n") if re.fullmatch(r"([0-9a-f]{2} ?)+", l.strip())).replace(" ", "")
		m = bytes.fromhex(h)
		assert len(m) == 16384, (self.name, len(m))
		return m

	def check_screen(self, keys, steps, opt=[]):
		for n in steps:
			m, s = self.ram(keys, n, opt), self.sym
			at = lambda a: m[a - 0x4000]
			RH = 12
			buf = 0x8000 - 192 - (33 * RH * 4 + 1)
			want = [[0] * 32 for _ in range(RH * 4)]
			for i in range(8 * RH):
				t = self.tiles[at(s["_MAP_BUFF"] + i)]
				for j in range(16): want[i // 8 * 4 + j // 4][i % 8 * 4 + j % 4] = t[j]
			for i in (3, 2, 1, 0):
				a = s["_SPRITES"] + 21 * i
				x, y, f = at(a), at(a + 1), at(a + 2)
				if f != 255:
					for j in range(16): want[y + j // 4][x + j % 4] = self.sprites[f][j]
			if "_BULLETS" in s:
				for i in range(self.values.get("MAX_BULLETS", 2)):
					a = s["_BULLETS"] + 8 * i
					if at(a): want[at(a + 2)][at(a + 1)] = 0x97
			w = 14 if "_GET_PICKUP" in s else 10
			for i in range(w): want[at(s["_CAM_Y"]) + 1][1 + i] = at(s["_HUD_TEXT"] + i)
			for y in range(RH * 4):
				got = list(m[buf + 1 + 33 * y - 0x4000:][:33])
				if got != want[y] + [0x76]:
					fail(self.name, "step %d, row %d on screen is\n  %s and should be\n  %s" % (n, y, bytes(got).hex(), bytes(want[y]).hex()))


failed = 0


def fail(name, s):
	global failed
	failed += 1
	print("%s FAILS: %s" % (name, s))


def check(name, what, ok):
	if not ok: fail(name, what)


def test(f):
	if not ONLY or f.__name__ in ONLY:
		before = failed
		g = f()
		if failed == before: print("%-12s ok, %d bytes free" % (f.__name__, g.free))


def pix(*rows):
	"""8x8 block pixels, # = white, to 16 codes"""
	o = []
	for y in range(0, 8, 2):
		for x in range(0, 8, 2):
			b = [rows[y + j][x + i] != "#" for j in (0, 1) for i in (0, 1)]
			v = b[0] | b[1] << 1 | b[2] << 2
			o.append((7 - v) | 128 if b[3] else v)
	return o


COIN = bytes.fromhex("80030380058705850587828580838380")
COIN2 = pix("........", "...##...", "...##...", "...##...", "...##...", "...##...", "...##...", "........")
FANTY = [bytes.fromhex("07000084000505000000000081048104"), bytes.fromhex("07000084000505000000000004810481")]
with_fanty = lambda s: s[:16] + FANTY + s[16:]
keys = lambda s: [k for part in s.split() for n, k in [re.fullmatch(r"(\d+)([A-Z]*)", part).groups()] for k in [k] * int(n)]
ROOM = """
11111111
10000001
10000001
10000001
10000001
10000001
10000001
10000001
10000001
10000001
%s
33333333
"""


@test
def boxes():
	"""A box is pushed until something stops it, and enemies turn back at it"""
	g = Game("boxes", "PLAYER_PUSH_BOXES", "PLAYER_NUM_OBJETOS", map=ROOM % "100E0001", enems="room 0\nenemy 1 6 10 4 10\n")
	k = keys("6 60P 60 10O 60")
	r = g.play(k, "gpx", *[("map_buff", 80 + x) for x in range(8)], "enems", ("enems", 3), "gpy")
	boxes = [[x for x in range(8) if s[1 + x] == 14] for s in r]
	check(g.name, "always one box", all(len(b) == 1 for b in boxes))
	check(g.name, "it moves from 3 to the right, one tile at a time", boxes[0] == [3] and boxes[-1][0] > 3 and all(b[0] - a[0] in (0, 1) for a, b in zip(boxes, boxes[1:])))
	check(g.name, "the player is never in it", all(s[0] + 2 < b[0] * 4 or s[0] + 1 > b[0] * 4 + 3 for s, b in zip(r, boxes) if s[11] > 36))
	# Once the box is at rest, the enemy stays at its right
	rest = next(i for i in range(len(r)) if all(b == boxes[-1] for b in boxes[i:]))
	check(g.name, "the enemy turns back", all(s[10] >= boxes[-1][0] * 4 + 4 for s in r[rest + 12:] if s[9] == 1))
	check(g.name, "the box is never over the enemy", all(s[10] >= b[0] * 4 + 4 for s, b in zip(r, boxes)))
	check(g.name, "the enemy moves between the box and the wall", {s[10] for s, b in zip(r, boxes) if b == [4]} == set(range(20, 25)))
	g.check_screen(k, range(5, 190, 13))
	return g


@test
def boxes_at_the_end():
	"""With a box next to the end of its way, an enemy waits there: it does not go beyond"""
	g = Game("boxes_end", "PLAYER_PUSH_BOXES", "PLAYER_NUM_OBJETOS", map=ROOM % "100E0001", enems="room 0\nenemy 1 5 10 4 10\n")
	r = g.play(keys("6 100P 40"), *[("map_buff", 80 + x) for x in range(8)], ("enems", 3))
	check(g.name, "the box is next to it", r[-1][4] == 14)
	check(g.name, "the enemy stays between 16 and 20: %s" % sorted({s[8] for s in r}), all(16 <= s[8] <= 20 for s in r))
	os.remove(TOP + "/demos/boxes_end.p")
	return g


@test
def boxes_blocked():
	"""Boxes stop at walls, at other boxes, and at hotspots"""
	g = Game("boxes_blocked", "PLAYER_PUSH_BOXES", "PLAYER_NUM_OBJETOS", map=(ROOM % "100E0E01").replace("10000001\n100E", "10E00001\n100E", 1).replace("\n10000001\n10E", "\n13333001\n10E", 1), enems="")
	k = keys("4 90P")
	r = g.play(k, *[("map_buff", 80 + x) for x in range(8)])
	check(g.name, "two boxes side by side", [x for x in range(8) if r[-1][x] == 14] == [4, 5])
	g2 = Game("boxes_blocked", "PLAYER_PUSH_BOXES", "PLAYER_NUM_OBJETOS", map=ROOM % "100E0001", enems="room 0\nobject 5 10\n")
	r = g2.play(k, *[("map_buff", 80 + x) for x in range(8)])
	check(g.name, "not over an object", r[-1][4] == 14 and r[-1][5] == 17)
	g2.check_screen(k, [80])
	os.remove(TOP + "/demos/boxes_blocked.p")
	return g


@test
def diagonal():
	"""Routes on both axes: each one goes and comes back on its own, at the same speed"""
	air = "\n11111111" + "\n10000001" * 10 + "\n33333333\n"
	g = Game("diagonal", "ENABLE_DIAGONAL_ENEMS", "PLAYER_NUM_OBJETOS", map=air, start=(1, 10),
		enems="room 0\nenemy 1 1 1 3 6\nenemy 2 6 8 3 3 2\nenemy 3 4 1 4 9\n")
	r = g.play(keys("250"), *[("enems", 8 * i + j) for i in range(3) for j in (3, 4)], "en_ct")

	def wave(a, b, n):
		"""n steps after leaving a for b, and back"""
		if a == b: return a
		n %= 2 * abs(b - a)
		return a + (1 if b > a else -1) * min(n, 2 * abs(b - a) - n)
	seen = [set(), set()]
	for s in r[:250]:
		ct = s[6]
		for i, (x1, y1, x2, y2, steps) in enumerate(((1, 1, 3, 6, 1), (6, 8, 3, 3, 2), (4, 1, 4, 9, 1))):
			want = (wave(x1 * 4, x2 * 4, ct // steps), wave(y1 * 4, y2 * 4, ct // steps))
			if s[i * 2:i * 2 + 2] != want:
				fail(g.name, "enemy %d is at %s after %d steps, and should be at %s" % (i, s[i * 2:i * 2 + 2], ct, want))
				return g
			if i < 2: seen[i].add(want)
	check(g.name, "it is not a line: %d and %d places" % tuple(len(s) for s in seen), all(len(s) > 30 for s in seen))
	g.check_screen(keys("250"), range(5, 240, 47))

	# A platform takes the player with it, on both axes
	h = Game("diagonal_platform", "ENABLE_DIAGONAL_ENEMS", "PLAYER_NUM_OBJETOS", map=air, start=(1, 3), enems="room 0\nenemy 4 1 4 4 9 2\n")
	r = h.play(keys("240"), "gpx", "gpy", ("enems", 3), ("enems", 4), ("player", 11))
	check(h.name, "the player stays on it: %s" % {(s[0] - s[2], s[1] - s[3]) for s in r[40:]}, len({s[0] - s[2] for s in r[40:]}) == 1 and all(s[3] - s[1] in (3, 4, 5) for s in r[40:]))
	check(h.name, "and goes all the way", {s[0] for s in r} >= set(range(4, 17)))
	os.remove(TOP + "/demos/diagonal_platform.p")

	# With boxes, they turn back at obstacles, also when only a corner touches them
	rows = ["11111111", "10000001", "10010001", "10000001", "10000101", "10000001", "11000001", "10001001", "10000001", "10000001", "10000001", "33333333"]
	b = Game("diagonal_boxes", "ENABLE_DIAGONAL_ENEMS PLAYER_PUSH_BOXES", "PLAYER_NUM_OBJETOS", map="\n" + "\n".join(rows) + "\n", start=(6, 10),
		enems="room 0\nenemy 1 1 1 5 8\nenemy 2 6 9 2 2 2\nenemy 3 4 9 1 3\n")
	r = b.play(keys("250"), *[("enems", 8 * i + j) for i in range(3) for j in (3, 4)])
	places = [{s[i * 2:i * 2 + 2] for s in r[1:]} for i in range(3)]
	bad = [(i, p) for i in range(3) for p in places[i] if any(rows[(p[1] + dy) // 4][(p[0] + dx) // 4] != "0" for dx in (0, 3) for dy in (0, 3))]
	check(b.name, "never inside an obstacle: %s" % bad[:4], not bad)
	check(b.name, "and they do not get stuck: %s" % [len(p) for p in places], all(len(p) > 15 for p in places))
	os.remove(TOP + "/demos/diagonal_boxes.p")
	return g


@test
def jetpac():
	g = Game("jetpac", "PLAYER_HAS_JETPAC ENABLE_PICKUPS", "PLAYER_HAS_JUMP PLAYER_NUM_OBJETOS", {"PLAYER_NUM_PICKUPS": 6}, start=(3, 10),
		map="11111111\n10000001\n10C00C01\n10000001\n10011001\n10000001\n1C0000C1\n10000001\n11000011\n10C00C01\n10000001\n33333333", tiles={12: COIN, 13: COIN2}, beh={12: 64, 13: 64})
	k = keys("4 40M 12 30M 40")
	y = [s[0] for s in g.play(k, "gpy")]
	check(g.name, "it goes up", y[44] < y[4] - 6)
	check(g.name, "no faster than 56 / 64 cells per step", all(b - a >= -1 for a, b in zip(y, y[1:])) and y[4] - y[44] <= 40 * 56 / 64 + 1)
	check(g.name, "it goes down", y[-1] == 40)
	g.check_screen(k, [20, 50, 100])
	return g


TOP_PLAYER = [
	pix("..###...", ".#####..", ".##.#...", ".#####..", "..###...", ".#####..", ".#####..", ".##.##.."),
	pix("..###...", ".#####..", ".##.#...", ".#####..", "..###...", ".#####..", ".#####..", "..###...")]
flip = lambda rows: [r[::-1] for r in rows]
TOP_LEFT = [
	pix("...###..", "..#####.", "...#.##.", "..#####.", "...###..", "..#####.", "..#####.", "..##.##."),
	pix("...###..", "..#####.", "...#.##.", "..#####.", "...###..", "..#####.", "..#####.", "...###..")]
TOP_UP = [
	pix("..####..", ".######.", ".######.", "..####..", ".######.", "#.####.#", "..####..", "..#....."),
	pix("..####..", ".######.", ".######.", "..####..", ".######.", "#.####.#", "..####..", ".....#..")]
TOP_DOWN = [
	pix("..####..", ".######.", ".#.##.#.", "..####..", ".######.", "#.####.#", "..####..", "..#....."),
	pix("..####..", ".######.", ".#.##.#.", "..####..", ".######.", "#.####.#", "..####..", ".....#..")]
top_view = lambda s: TOP_PLAYER + TOP_LEFT + TOP_UP + TOP_DOWN + s[8:]


@test
def top_view_game():
	"""Four directions, corridors one tile wide, boxes and shots in all directions"""
	m = "11111111\n10000001\n10110101\n10100001\n100E0E01\n11101011\n10000001\n10101101\n100E0001\n10110101\n10000001\n11111111"
	g = Game("top_view", "PLAYER_MOGGY_STYLE PLAYER_CAN_FIRE PLAYER_PUSH_BOXES", "PLAYER_NUM_OBJETOS", {"MAX_BULLETS": 3}, map=m, start=(1, 10), sprites=top_view,
		enems="room 0\nenemy 1 6 1 6 4 2\nenemy 2 1 6 6 6 2\n")
	fr = ("sprites", 2)
	r = g.play(keys("4 20Q 6 20P 6 20O 6 20A 6"), "gpx", "gpy", fr)
	check(g.name, "up", r[24][1] < r[4][1] and r[14][2] in (4, 5))
	check(g.name, "right", r[40][2] in (0, 1))
	check(g.name, "left", r[66][2] in (2, 3))
	check(g.name, "down", r[95][2] in (6, 7, 255) and r[94][2] in (6, 7, 255) and r[-1][1] >= 40)
	check(g.name, "stops when nothing is pressed", r[-1][:2] == r[-3][:2])
	# From the bottom left, up the left corridor to row 8, and push the box at 3, 8 to the right
	k = keys("4 8Q 4 40P 10")
	r = g.play(k, "gpx", "gpy", *[("map_buff", 64 + x) for x in range(8)])
	check(g.name, "box pushed sideways", [x for x in range(8) if r[-1][2 + x] == 14][0] > 3)
	g.check_screen(k, range(3, 66, 9))
	# Shots: up and right from the corner
	k = keys("4 1M 26 2Q 4 1M 30")
	r = g.play(k, "bullets", ("bullets", 1), ("bullets", 2), ("bullets", 4), ("bullets", 3))
	shots = [s for s in r if s[0]]
	check(g.name, "shots up and right", any(s[3] == 254 and s[4] == 0 for s in shots) and any(s[3] == 0 and s[4] == 2 for s in shots))
	check(g.name, "shots end", r[-1][0] == 0)
	g.check_screen(k, list(range(5, 17)) + list(range(36, 50)))
	return g


@test
def fake_side_view():
	g = Game("fake_side_view", "PLAYER_MOGGY_STYLE FAKE_SIDE_VIEW", "PLAYER_NUM_OBJETOS", map=ROOM % "10000001", start=(3, 5), sprites=top_view, enems="")
	r = g.play(keys("4 10Q 6 10O 6 10A 6"), ("sprites", 2), "gpy")
	check(g.name, "faces only left and right", {s[0] for s in r} <= {0, 1, 2, 3} and len({s[0] for s in r}) == 4 or {s[0] for s in r} == {0, 1, 2, 3})
	check(g.name, "moves up", min(s[1] for s in r) < 20)
	return g


@test
def firing():
	"""Two shots kill an enemy, walls stop bullets, and holding the button fires once"""
	g = Game("firing", "PLAYER_CAN_FIRE", "PLAYER_NUM_OBJETOS PLAYER_KILLS_ENEMIES", {"ENEMS_LIFE_GAUGE": 2, "BUTTON_JUMP": "sp_UP"},
		map=ROOM.replace("10000001\n%s", "10000001\n%s") % "10000001", enems="room 0\nenemy 1 6 10 5 10 2\nenemy 3 5 6 2 6 2\nenemy 4 3 9 3 4 2\n")
	r = g.play(keys("4 30M 10"), "bullets", ("bullets", 8), "gpy")
	check(g.name, "one shot if held", sum(1 for a, b in zip(r, r[1:]) if b[0] and not a[0]) == 1 and not any(s[1] for s in r))
	check(g.name, "fire is not jump", all(s[2] == 40 for s in r))
	k = keys("4 1M 14 1M 14 1M 30")
	r = g.play(k, "bullets", "enems", "en_life", "room_flags", ("bullets", 1))
	check(g.name, "first shot hurts", 1 in {s[2] for s in r} and next(s for s in r if s[2] == 1)[1] == 1)
	check(g.name, "second kills", r[-1][1] == 0 and r[-1][3] == 1 and 8 in {s[1] for s in r})
	check(g.name, "third one reaches the wall", max(s[4] for s in r if s[0]) in (26, 27))
	g.check_screen(k, range(4, 64))
	# To the left, against the wall: nothing comes out
	r = g.play(keys("4 6O 1M 6"), "bullets")
	check(g.name, "not into a wall", not any(s[0] for s in r))
	r = g.play(keys("4 20P 4O 3 1M 12"), "bullets", ("bullets", 3), ("bullets", 1))
	x = [s[2] for s in r if s[0]]
	check(g.name, "to the left", len(x) > 3 and all(a - b == 2 for a, b in zip(x, x[1:])))
	return g


@test
def fanties():
	"""A fanty comes to the player, but not if he is hidden. The dead come back as fanties"""
	m = ROOM % "1009A001"
	common = dict(map=m, sprites=with_fanty, enems="room 0\nenemy 5 6 2 6 2\nenemy 1 6 10 5 10 2\n", beh={9: 2, 10: 2},
		tiles={9: pix("...#....", ".#.#.#..", ".#.#.#.#", ".#.###.#", ".#######", "..#####.", "..#####.", "..#####."), 10: pix("....#...", "..#.#.#.", "#.#.#.#.", "#.###.#.", "#######.", ".#####..", ".#####..", ".#####..")})
	g = Game("fanties", "ENABLE_FANTIES RANDOM_RESPAWN PLAYER_CAN_FIRE", "PLAYER_NUM_OBJETOS", {"BUTTON_JUMP": "sp_UP", "ENEMS_LIFE_GAUGE": 1}, **common)
	life = ("player", 14)
	r = g.play(keys("120"), ("enems", 3), ("enems", 4), life, "gpx", "gpy")
	far = lambda s: abs(s[0] - s[3]) + abs(s[1] - s[4])
	check(g.name, "it gets to the player", min(map(far, r)) < 5 and r[-1][2] < 5)
	check(g.name, "less than a cell per step", all(abs(a[0] - b[0]) <= 1 and abs(a[1] - b[1]) <= 1 for a, b in zip(r, r[1:])))
	check(g.name, "it stays in the room", all(s[0] <= 28 and s[1] <= 44 for s in r))
	g.check_screen(keys("120"), range(5, 115, 11))
	# Hidden in the grass at 3, 10
	r = g.play(keys("4 9P 90"), ("enems", 3), ("enems", 4), life, "gpx", "gpy")
	check(g.name, "hidden, it goes away", 12 <= r[-1][3] <= 17 and far(r[-1]) > 20)
	# Fire at the walking one until it is a fanty
	r = g.play(keys(" ".join(["1M 5"] * 90)), ("enems", 8), ("enems", 11), "room_flags")
	ty = [s[0] for s in r]
	check(g.name, "dead, then back as a fanty", 8 in ty and 9 in ty and 5 in ty and ty.index(8) < ty.index(9) < ty.index(5))
	return g


@test
def animated_tiles():
	"""Tiles alternate, pick-ups add up, and those got do not come back"""
	m = """
11111111 | 11111111
10000001 | 10000001
10000001 | 10000001
10000001 | 1000C001
1000C001 | 10055501
10555501 | 10000001
10000001 | 10000001
1C0000C1 | 10C00001
15500551 | 10555001
10000000 | 00000001
10C0A0C0 | 0C0A0C01
33333333 | 33333333"""
	fire = [pix("...#....", "..##..#.", "..###...", ".#####..", ".##.##..", "##...##.", ".##.##..", "..###..."), pix("....#...", ".#..#...", "...###..", "..####..", ".##.###.", ".#...##.", ".##.##..", "..###...")]
	g = Game("animated_tiles", "ENABLE_PICKUPS ENABLE_ANIMATED_TILES", "PLAYER_NUM_OBJETOS", {"PLAYER_NUM_PICKUPS": 9}, map=m, size=(2, 1), enems="",
		tiles={12: COIN, 13: COIN2, 10: fire[0], 11: fire[1]}, beh={12: 64, 13: 64, 10: 1, 11: 1})
	k = keys("80")
	r = g.play(k, ("map_buff", 82), ("map_buff", 84), "upd_n")
	turn = [i for i, (a, b) in enumerate(zip(r, r[1:])) if a[0] != b[0]]
	check(g.name, "the coin turns every 16 steps", {s[0] for s in r} == {12, 13} and {b - a for a, b in zip(turn, turn[1:])} == {16})
	check(g.name, "one tile per step", max(s[2] for s in r) == 1)
	g.check_screen(k, range(20, 60, 3))
	k = keys("4 8P 6PM 30P 12 30P 4 30O 4 40O 6")
	r = g.play(k, ("player", 17), "n_pant", "pk_left", ("map_buff", 82), ("player", 14))
	check(g.name, "it gets coins", r[-1][0] >= 3)
	check(g.name, "one by one", all(b[0] - a[0] in (0, 1) for a, b in zip(r, r[1:])))
	rooms = [s[1] for s in r]
	check(g.name, "it goes to the other room and comes back", 1 in rooms and rooms[-1] == 0)
	back = len(rooms) - rooms[::-1].index(1)
	check(g.name, "those got are not there", r[back][3] == 0 and r[back][2] < 5)
	g.check_screen(k, range(4, len(k) - 1, 17))
	return g


@test
def jump_down():
	g = Game("jump_down", "JUMP_DOWN_PLATFORM PLAYER_WRAP_X", "PLAYER_NUM_OBJETOS", start=(3, 3),
		map="11111111\n10000001\n10000001\n00000000\n10555501\n10000001\n10000001\n10555501\n10000001\n00000000\n00000000\n33333333", enems="")
	y = [s[0] for s in g.play(keys("10 2A 20 2A 30"), "gpy")]
	check(g.name, "one platform each time", y[9] == 12 and y[30] == 24 and y[-1] == 40)
	r = g.play(keys("10 2A 20 2A 20 40P 6"), "gpx", "n_pant")
	x = [s[0] for s in r]
	check(g.name, "out by the right, in by the left", any(b < a - 20 for a, b in zip(x, x[1:])) and all(s[1] == 0 for s in r))
	r = g.play(keys("10 2A 20 2A 20 40O 6"), "gpx")
	x = [s[0] for s in r]
	check(g.name, "and the other way", any(b > a + 20 for a, b in zip(x, x[1:])))
	return g


@test
def scripting():
	"""Every condition, command and variable of the ZX81's MSC4, by what it leaves in the flags"""
	# A clause for each condition: what should be true sets a bit in $1, and what should not, in $2
	good = ["1 = 1", "1 < 2", "2 > 1", "2 >= 2", "2 <= 2", "1 <> 2", "PLAYER TOUCHES 1, 10", "PLAYER IN_X 4, 9", "PLAYER IN_Y 40, 40", "PLAYER NOT FALLING",
		"PLAYER STILL", "TILE AT 0, 0 = 1", "BEH AT 0, 0 = 8", "$20 = 0", "NPANT = 0", "TX = 1", "TY = 10", "TN = 0", "200 > 100", "PX = 4", "PY = 40"]
	bad = ["1 = 2", "2 < 1", "2 < 2", "1 > 1", "1 >= 2", "1 <> 1", "PLAYER TOUCHES 2, 10", "PLAYER TOUCHES 1, 9", "PLAYER IN_X 5, 9", "PLAYER IN_X 1, 3", "PLAYER FALLING", "100 > 200"]
	any_ = "".join("\tIF %s\n\tTHEN\n\t\tINC $%d 1\n\tEND\n" % (c, f) for f, l in ((1, good), (2, bad)) for c in l)
	script = """
ITEM SLOT = 30
ALIAS %%A = 3
ENTERING GAME
	IF TRUE
	THEN
		%%A = 5
		INC %%A 3
		DEC %%A 1
		$4 = %%A
		$5 = 6
		$$5 = 44
		$7 = $$5
		SUB $4 2
		CALL S
	END
	IF 1 = 1
	IF 1 = 2
	THEN
		$8 = 99
	END
END
SUB S
	IF TRUE
	THEN
		INC $9 1
	END
END
ENTERING ANY
%s	IF TRUE
	THEN
		SET TILE 5, 5 = 1
		$10 = TILE AT 5, 5
		$11 = BEH AT 5, 5
		SET BEH 6, 6 = 128
		$12 = BEH AT 6, 6
		DECOS
			2, 5, 2
			3, 5, 3
		END
		$13 = TILE AT 3, 5
		OBJS = 3
		DEC LIFE 2
		$14 = LIFE
		EXTERN 7, $9
		CALL S
		PRINT TILE 6, 5 = 0
	END
	IF PARAM > 4
	THEN
		INC $16 1
		RERUN 4
	END
	IF PARAM = 4
	THEN
		INC $17 1
		BREAK
	END
	IF TRUE
	THEN
		$8 = 98
	END
END
PLAYER GOT SOMETHING
	IF HOTSPOT = 3
	THEN
		INC $18 1
	END
END
PLAYER KILLS ENEMY
	IF TRUE
	THEN
		$19 = EN_T
		$20 = EN_N
		$21 = KILLED
	END
END
ON ENEMY TOUCHED
	IF TRUE
	THEN
		INC $22 1
	END
END
PRESS FIRE AT ANY
	IF TRUE
	THEN
		INC $23 1
	END
END
PRESS FIRE AT SCREEN 0
	IF TRUE
	THEN
		INC $24 1
		RECHARGE
		$25 = LIFE
	END
END
""" % any_
	g = Game("scripting", "ACTIVATE_SCRIPTING PLAYER_CAN_FIRE", "PLAYER_NUM_OBJETOS", {"BUTTON_JUMP": "sp_UP"}, map=ROOM % "10000001", script=script,
		enems="room 0\nrefill 3 10\nenemy 3 6 10 5 10 4\nenemy 2 1 4 3 4 2\n",
		custom={"// EXTERN n, m in the script": "\t\tflags [15] = n + m;"})
	k = keys("4 1A 3 1A 3 20P 1M 40 30P 20")
	f = lambda n: ("flags", n)
	r = g.play(k, *[f(i) for i in range(26)], ("player", 15), ("player", 14), opt=[])
	s = r[2]
	n = 2                                       # ENTERING ANY runs twice, because of RERUN
	# The second time, the tiles set in the first one do not change these conditions
	check(g.name, "true conditions: %d of %d" % (s[1], n * len(good)), s[1] == n * len(good))
	check(g.name, "false conditions: %d" % s[2], s[2] == 0)
	check(g.name, "arithmetic %s" % (s[3:8],), s[3] == 7 and s[4] == 5 and s[5] == 6 and s[6] == 44 and s[7] == 44)
	check(g.name, "one false condition is enough, BREAK stops", s[8] == 0)
	check(g.name, "CALL %d" % s[9], s[9] == 3)
	check(g.name, "tiles %s" % (s[10:14],), s[10:14] == (1, 8, 128, 3))
	check(g.name, "LIFE and OBJS", s[14] == 1 and s[26] == 3 and s[27] == 1)
	check(g.name, "EXTERN %d" % s[15], s[15] == 9)
	check(g.name, "RERUN", s[16:18] == (1, 2) or s[16:18] == (1, 1))
	check(g.name, "PRESS FIRE runs when A is pressed %s" % (r[14][23:26],), r[14][23:26] == (2, 2, 5))
	e = r[-1]
	check(g.name, "PLAYER GOT SOMETHING, once", e[18] == 1)
	check(g.name, "PLAYER KILLS ENEMY %s" % (e[19:22],), e[19:22] == (3, 0, 1))
	g.check_screen(k, [6, 12])
	os.remove(TOP + "/demos/scripting.p")
	return g


@test
def text_box():
	"""It leaves the screen as it was"""
	g = Game("text_box", "ACTIVATE_SCRIPTING", "PLAYER_NUM_OBJETOS", map=ROOM % "10000001", enems="", script="""
TEXT WIDTH = 26
ENTERING GAME
	IF TRUE
	THEN
		TEXT BOX "HELLO"
	END
END
PRESS FIRE AT ANY
	IF TRUE
	THEN
		TEXT BOX "0123456789 A-Z, * / ( ) : ; < > ? THIS ONE IS LONGER, SO IT TAKES SEVERAL LINES.|AND A NEW LINE."
	END
END
""")
	def shots(*keys):
		a = []
		for x in keys: a += ["-k", x]
		for t in (190, 250, 330): a += ["-s", "%d:%s/%d.pgm" % (t, g.dir, t)]
		subprocess.run([TOP + "/tools/emu/zx81", ROM, g.dir + "/src/game.p", "340"] + a, capture_output=True)
		return [open("%s/%d.pgm" % (g.dir, t), "rb").read() for t in (190, 250, 330)]
	before, during, after = shots("120-126:M", "150-155:M", "200-205:A", "280-285:M")
	check(g.name, "it is shown", before != during)
	check(g.name, "and leaves nothing behind", before == after)
	os.remove(TOP + "/demos/text_box.p")
	return g


if __name__ == "__main__":
	print("%s" % ("%d FAILED" % failed if failed else "All right"))
	sys.exit(failed > 0)
