#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Rooms wider than the screen (ROOM_W), against the normal ones.

  Z88DK=/path tests/wide.py zx81.rom [FROM TO]

Makes random games, twice: in rooms of 8 tiles, and in the first 8 columns of rooms
of 15 or 16. Whatever the keys, both have to do the same. Then, the same options with
random wide rooms. In all of them, the picture has to be what the camera should see.
"""
import os, random, shutil, sys

A, B = (int(sys.argv[2]), int(sys.argv[3])) if len(sys.argv) > 3 else (0, 8)
sys.argv = sys.argv[:2] + ["none"]
import options
from options import Game, check, fail, with_fanty

SCRIPT = """
ENTERING ANY
	IF TRUE
	THEN
		INC $1 1
		SET TILE 5, 2 = 2
	END
END
PLAYER GOT SOMETHING
	IF TRUE
	THEN
		$2 = HOTSPOT
	END
END
ON ENEMY TOUCHED
	IF TRUE
	THEN
		INC $3 1
	END
END
PRESS FIRE AT ANY
	IF TRUE
	THEN
		SET TILE 2, 3 = 1
		DECOS
			3, 1, 2
			2, 1, 3
		END
	END
END
"""
SAME = "PLAYER:18 GPX GPY N_PANT CAM_Y MAINCOUNTER PLAYING ENEMS:24 HS_T HS_X HS_Y HUD_TEXT:10 SEED:2 FANTIES:24 EN_LIFE:3 PK_LEFT TA_N UPD_END:0 FLAGS:16 MOVED_X MOVED_Y".split()


def make(r, w, h, high, alone, diagonal):
	"""Map, enemies and hotspots. alone: a room of 8 with walls, in a wide one"""
	rooms, en, big = [], [], w if not alone else 8
	for n in range(4):
		t = [[r.choices([0, 1, 5, 6, 7, 10, 9, 14], [66, 10, 6, 2, 2, 4, 5, 5])[0] for _ in range(big)] for _ in range(high)]
		if alone:
			for l in t: l[0] = l[7] = 1
		for y in (1, 2, 3):
			for x in (2, 3, 4): t[y][x] = 0
		free = [(x, y) for y in range(high) for x in range(big) if t[y][x] == 0 and (x, y) != (2, 2)]
		en.append("room %d" % n)
		en.append("%s %d %d" % ((r.choice(["object", "refill"]),) + r.choice(free)))
		for _ in range(3):
			x, y = r.randrange(1, big - 1), r.randrange(high)
			x2, y2 = r.choice([(r.randrange(1, big - 1), y), (x, r.randrange(high))])
			if diagonal and r.random() < .6: x2, y2 = r.randrange(1, big - 1), r.randrange(high)
			en.append("enemy %d %d %d %d %d %d" % (r.choice([1, 2, 3, 4, 5]), x, y, x2, y2, r.choice([1, 2])))
		rooms.append(t)

	def text(wide):
		o = ""
		for a in ([0], [1], [2], [3]) if alone else ([0, 1], [2, 3]):
			for y in range(high): o += "".join("".join("%X" % t for t in rooms[n][y]) + "1" * (wide - big) for n in a) + "\n"
		return o
	return text, "\n".join(en) + "\n"


def ram(g, k, n):
	m = g.ram(k, n)
	return lambda name, i=0: m[g.sym["_" + name] + i - 0x4000], m


def picture(g, at, m, w, high):
	"""What the camera sees, from the variables"""
	s = g.sym
	cx, cy = at("CAM_X"), at("CAM_Y")
	want = {}
	for i in range(w * high):
		t = g.tiles[at("MAP_BUFF", i)]
		for j in range(16): want[i // w * 4 + j // 4, i % w * 4 + j % 4] = t[j]
	for i in (3, 2, 1, 0):
		x, y, f = (at("SPRITES", 3 * i + j) for j in range(3))
		if f != 255:
			for j in range(16): want[y + j // 4, x + j % 4] = g.sprites[f][j]
	if "_BULLETS" in s:
		for i in range(2):
			if at("BULLETS", 8 * i): want[at("BULLETS", 8 * i + 2), at("BULLETS", 8 * i + 1)] = 0x97
	pic = [[want[cy + y, cx + x] for x in range(32)] for y in range(24)]
	for i in range(14 if "_GET_PICKUP" in s else 10): pic[1][1 + i] = at("HUD_TEXT", i)
	a = s["PIC_HIDDEN"] - 0x4000
	a = m[a] + 256 * m[a + 1] - 0x4000
	got = m[a:a + 33 * 24 + 1]
	full = bytes([0x76]) + b"".join(bytes(l) + bytes([0x76]) for l in pic)
	bad = [(i // 33, i % 33 - 1, got[i], full[i]) for i in range(len(full)) if got[i] != full[i]]
	return not bad, cx, cy, "row, column, is, should be: %s" % bad[:6]


for seed in range(A, B):
	r = random.Random(seed)
	w, high = r.choice([(15, 10), (15, 12), (16, 10), (16, 12), (15, 16)])
	on = [o for o in "PLAYER_PUSH_BOXES PLAYER_CAN_FIRE ENABLE_PICKUPS ENABLE_ANIMATED_TILES RESPAWN_ON_ENTER ACTIVATE_SCRIPTING ENABLE_DIAGONAL_ENEMS".split() if r.random() < .6] + ["ENABLE_FANTIES"]
	if seed % 2: on.append("PLAYER_MOGGY_STYLE")
	values = {"ROOM_H": high, "PLAYER_LIFE": 99, "TILANIM_PERIOD": 16}
	if "PLAYER_CAN_FIRE" in on: values.update(BUTTON_JUMP="sp_UP")
	args = dict(off="PLAYER_NUM_OBJETOS", beh={9: 64, 10: 0, 11: 0}, sprites=with_fanty, start=(2, 2), script=SCRIPT if "ACTIVATE_SCRIPTING" in on else None)
	k = []
	while len(k) < 400: k += [r.choice(["P", "O", "PQ", "OQ", "PM", "OM", "A", "PA", "Q", "OA", "M", ""])] * r.randint(2, 20)

	def build(name, rw, size, text, en):
		g = Game("wide", " ".join(on), values=dict(values, **({"ROOM_W": rw} if rw > 8 else {})), map=text(rw), size=size, enems=en, **args)
		g.name = "%s, seed %d" % (name, seed)
		return g

	text, en = make(r, w, high, high, True, "ENABLE_DIAGONAL_ENEMS" in on)
	a, b = build("normal", 8, (1, 4), text, en), build("wide", w, (1, 4), text, en)
	diff = 0
	# A fanty which gets to the right of the normal room stops there, and not in the wide one
	p = a.play(k, *[("enems", i * 8 + j) for i in range(3) for j in (0, 3)])
	last = next((i for i, s in enumerate(p) if any(s[j] == 5 and s[j + 1] >= 28 for j in (0, 2, 4))), 400)
	for n in r.sample(range(1, max(last, 8)), 6):
		(x, _), (y, m) = ram(a, k, n), ram(b, k, n)
		for v in SAME:
			v, _, size = v.partition(":")
			if "_" + v in a.sym and bytes(x(v, i) for i in range(int(size or 1))) != bytes(y(v, i) for i in range(int(size or 1))):
				fail(b.name, "%s is not the same in step %d: %s %s" % (v, n, *([q(v, i) for i in range(int(size or 1))] for q in (x, y)))); diff = 1; break
		# Animated tiles wait in normal rooms if there is something else to draw
		tile = lambda t: t & 254 if "ENABLE_ANIMATED_TILES" in on and 10 <= t < 14 else t
		if any(tile(x("MAP_BUFF", i * 8 + j)) != tile(y("MAP_BUFF", i * w + j)) for i in range(high) for j in range(8)): fail(b.name, "the room is not the same in step %d" % n)
		ok, cx, cy, bad = picture(b, y, m, w, high)
		check(b.name, "picture of step %d. %s" % (n, bad), ok)
		if diff: break

	text, en = make(r, w, high, high, False, "ENABLE_DIAGONAL_ENEMS" in on)
	g = build("wide rooms", w, (2, 2), text, en)
	seen = set()
	for n in range(3, 400, 23):
		y, m = ram(g, k, n)
		ok, cx, cy, bad = picture(g, y, m, w, high)
		seen.add((y("N_PANT"), cx, cy))
		check(g.name, "picture of step %d, camera at %d, %d. %s" % (n, cx, cy, bad), ok)
	print("seed %d, %d x %d: %d cameras in %d rooms, %d bytes free. %s" % (seed, w, high, len({c[1:] for c in seen}), len({c[0] for c in seen}), g.free, " ".join(on)))
	for x in (a, b, g): shutil.rmtree(x.dir)


os.remove(options.TOP + "/demos/wide.p")
if options.failed: sys.exit("%d FAILED" % options.failed)
print("Wide rooms are right")
