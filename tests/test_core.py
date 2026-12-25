#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Plays games/coins/game.p in the emulator and checks it against a model of the player.

  tests/run.sh does everything
  tests/test_core.py zx81.rom

A way to win the game without being hit is searched with the model (engine.h written
again in Python). The same keys are then played in the game, which must be won too.
Both must be in the same cell of the same room in every step, at 50 and 60 Hz, and
drawing must end before the picture starts. Build games/coins first.
Change the model when you change the movement in engine.h.
"""
import math, os, re, subprocess, sys
from collections import deque

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "games", "coins")
if len(sys.argv) != 2: sys.exit(__doc__)

text = re.sub(r"//.*", "", open(SRC + "/dev/config.h").read())
D = {k: int(v) for k, v in re.findall(r"^#define\s+(\w+)\s+(\d+)\s*$", text, re.M)}
BEH = [int(x) for x in re.search(r"comportamiento_tiles\s*\[\]\s*=\s*\{(.*?)\}", text, re.S)[1].split(",")]
W, H, RH = D["MAP_W"], D["MAP_H"], D["ROOM_H"]
MAXY = RH * 4 - 4
LOCK = 15
tiles = [int(c, 32) for l in open(SRC + "/map/mapa.txt") for c in l.split(";")[0] if c.isalnum()]
hotspots, enems, n = {}, {r: [] for r in range(W * H)}, 0
for l in open(SRC + "/enems/enems.txt"):
	l = l.split(";")[0].split()
	if not l: continue
	v = [int(x) for x in l[1:]]
	if l[0] == "room": n = v[0]
	elif l[0] == "enemy": enems[n].append((v + [1])[:6])
	else: hotspots[n] = (l[0], v[0] * 4, v[1] * 4)


def room_attr(n, opened):
	t = [tiles[(n // W * RH + y) * W * 8 + n % W * 8 + x] for y in range(RH) for x in range(8)]
	return [0 if c == LOCK and opened else BEH[c] for c in t], (t.index(LOCK) if LOCK in t else -1)


ATTR = {(n, o): room_attr(n, o) for n in range(W * H) for o in (0, 1)}


def tracks(n):
	"""Where the enemies of a room are in each step of their common period:
	for each step, a list of (type, x, y, y before, moved sideways)"""
	period = 1
	for t, x1, y1, x2, y2, st in enems[n]: period = math.lcm(period, max(1, (abs(x2 - x1) + abs(y2 - y1)) * 8 * st))
	es = [[t, x1 * 4, y1 * 4, y1 != y2, st, sorted((x1 + y1, x2 + y2)), x1 + y1 > x2 + y2] for t, x1, y1, x2, y2, st in enems[n]]
	pos = [[e[1], e[2], -1 if e[6] else 1] for e in es]
	out = [None]
	for ct in range(1, period + 1):
		now = []
		for (t, x1, y1, vert, st, _, back), p in zip(es, pos):
			old, m = p[1], 0
			k = enems[n][es.index([t, x1, y1, vert, st, _, back])]
			lo, hi = sorted((k[2] * 4, k[4] * 4) if vert else (k[1] * 4, k[3] * 4))
			if lo != hi and ct % st == 0:
				m = p[2]
				p[vert] += m
				if p[vert] == lo: p[2] = 1
				elif p[vert] == hi: p[2] = -1
			now.append((t, p[0], p[1], old, 0 if vert else m))
		out.append(now)
	out[0] = out[period]
	return out


TRACKS = [tracks(n) for n in range(W * H)]


def step(s, keys):
	"""s = room, x, y, vx, vy, jumping, count, ground, step in the room, hotspots got, lock open"""
	n, x, y, vx, vy, jumping, count, ground, ct, got, opened = s
	at, lock = ATTR[n, opened]
	attr = lambda a, b: at[b * 8 + a] if a < 8 and b < RH else 0
	gx, gy = x >> 6, y >> 6
	feet = gy + 4
	if "M" in keys:
		if not jumping:
			if ground: jumping, count, vy = 1, 0, -D["PLAYER_VY_INICIAL_SALTO"]
		elif count < D["PLAYER_JUMP_STEPS"]:
			vy = max(vy - D["PLAYER_INCR_SALTO"], -D["PLAYER_MAX_VY_SALTANDO"])
			count += 1
	else: jumping = 0
	vy = min(vy + D["PLAYER_G"], D["PLAYER_MAX_VY_CAYENDO"])
	y = max(0, min(y + vy, MAXY * 64))
	gy = y >> 6
	a, b = (gx + 1) >> 2, (gx + 2) >> 2
	ground = 0
	if vy < 0:
		c = gy >> 2
		if (attr(a, c) | attr(b, c)) & 8: vy, count, y = 0, D["PLAYER_JUMP_STEPS"], (c + 1) * 256
	else:
		if gy & 3:
			c = (gy + 3) >> 2
			r = attr(a, c) | attr(b, c)
			if r & 8 or (r & 4 and (feet - 1) >> 2 < c): gy = (c - 1) * 4
		if gy & 3 == 0:
			c = (gy >> 2) + 1
			if (attr(a, c) | attr(b, c)) & 12 or (c == RH and n // W == H - 1): ground, vy, y = 1, 0, gy * 64
	gy = y >> 6
	if "O" in keys: vx = max(vx - D["PLAYER_AX"], -D["PLAYER_MAX_VX"])
	elif "P" in keys: vx = min(vx + D["PLAYER_AX"], D["PLAYER_MAX_VX"])
	elif vx > 0: vx = max(0, vx - D["PLAYER_RX"])
	else: vx = min(0, vx + D["PLAYER_RX"])
	x = max(0, min(x + vx, 28 * 64))
	gx = x >> 6
	if vx:
		c, r1, r2 = (gx + 1) >> 2 if vx < 0 else (gx + 2) >> 2, gy >> 2, (gy + 3) >> 2
		if (attr(c, r1) | attr(c, r2)) & 8:
			x = (c * 4 + 3 if vx < 0 else c * 4 - 3) * 64
			vx = 0
			gx = x >> 6
			if lock >= 0 and not opened and lock in (r1 * 8 + c, r2 * 8 + c):
				if sum(hotspots[r][0] == "key" and got >> r & 1 for r in hotspots) > 0: opened = 1
	hit = attr((gx + 2) >> 2, (gy + 2) >> 2) & 1

	ct = (ct + 1) % (len(TRACKS[n]) - 1)
	for t, ex, ey, old, side in TRACKS[n][ct]:
		if t == 4:
			if vy >= 0 and feet <= old and (gy + 4 >= ey or (gy + 5 == ey and not ground)) and ex - 2 <= gx < ex + 3:
				gy, vy, ground = ey - 4, 0, 1
				y = gy * 64
				if side:
					c = (gx + 3 if side > 0 else gx) >> 2
					if not (attr(c, gy >> 2) | attr(c, (gy + 3) >> 2)) & 8 and 0 <= gx + side <= 28: gx += side
					x = gx * 64
		elif abs(ex - gx) < 3 and abs(ey - gy) < 3: hit = 1

	if n in hotspots and not got >> n & 1:
		_, hx, hy = hotspots[n]
		if abs(hx - gx) < 3 and abs(hy - gy) < 3: got |= 1 << n

	m = n
	if x == 0 and vx < 0 and n % W: n, x = n - 1, 28 * 64
	elif x == 28 * 64 and vx > 0 and n % W < W - 1: n, x = n + 1, 0
	if y == 0 and vy < 0:
		if n >= W: n, y, vy = n - W, MAXY * 64, -D["PLAYER_MAX_VY_SALTANDO"]
		else: vy = 0
	elif y == MAXY * 64 and vy > 0 and n // W < H - 1: n, y = n + W, 0
	if n != m: ct = 0
	return (n, x, y, vx, vy, jumping, count, ground, ct, got, opened), hit


def route(start):
	"""Keys to get another hotspot without being hit. Similar states count as one"""
	alike = lambda s: (s[0], s[1] >> 6, s[2] >> 6, (s[3] > 0) - (s[3] < 0), s[4] >> 5, s[5], s[7], s[8] >> 4, s[10])
	todo, seen, known = deque([start]), {start: None}, {alike(start)}
	while todo:
		s = todo.popleft()
		for k in ("", "P", "O", "M", "PM", "OM"):
			t, hit = step(s, k)
			if hit or t in seen or (t[9] == start[9] and alike(t) in known): continue
			known.add(alike(t))
			seen[t] = (s, k)
			if t[9] != start[9]:
				keys = []
				while seen[t]:
					t, k = seen[t]
					keys.append(k)
				return keys[::-1]
			todo.append(t)
	return None


objects = lambda s: sum(h[0] == "object" and s[9] >> r & 1 for r, h in hotspots.items())
s = (D["SCR_INICIO"], D["PLAYER_INI_X"] * 256, D["PLAYER_INI_Y"] * 256, 0, 0, 0, 0, 1, 0, 0, 0)
keys, want = [], []
while objects(s) < D["PLAYER_NUM_OBJETOS"]:
	r = route(s)
	if r is None: sys.exit("The model can't finish the game: stuck in room %d with %d objects" % (s[0], objects(s)))
	for k in r:
		s, _hit = step(s, k)
		want.append((s[1] >> 6, s[2] >> 6, s[0]))
	keys += r
	print("Room %d: %s, after %d steps" % (s[0], hotspots[s[0]][0], len(keys)))
visited = len({w[2] for w in want})

sym = {}
for l in open(SRC + "/dev/game.map"):
	g = re.match(r"(\w+)\s+=\s+([0-9A-F]{4,})", l)
	if g: sym[g[1].upper()] = g[2][-4:]

failed = False
for name, opt in (("50 Hz", []), ("60 Hz", ["-ntsc"])):
	# The route starts with the first step, so that the enemies are where the model says
	base = [HERE + "/../tools/emu/zx81", sys.argv[1], SRC + "/game.p", str(500 + len(keys) * 5), "-k", "120-126:M", "-from", "121", "-r", ",".join(keys)] + opt
	run = lambda a: subprocess.run(base + a, capture_output=True, text=True).stdout
	out = run(["-m", sym["_UPD_BEGIN"], "-t", sym["_GPX"], "-t", sym["_GPY"], "-t", sym["_N_PANT"], "-t", sym["_SUCCESS"]])
	got = [tuple(int(v) & 255 for v in re.findall(r"=(\d+)", l)) for l in out.splitlines() if re.match(r"f\d+ ", l)]
	got = [g[:3] for g in got[1:]]
	bad = next((i for i, (a, b) in enumerate(zip(want, got)) if a != b), None)
	# There is no drawing after the winning step
	won = bad is None and len(got) == len(want) - 1
	if "IY changed" in out: print("IY was changed: the display needs it"); failed = True
	out = run(["-v", "-m", sym["_UPD_BEGIN"], "-m", sym["_UPD_END"]])
	t = [(int(a), int(b)) for a, b in re.findall(r"^%s .*since-prev (\d+) user-since-prev (\d+)" % sym["_UPD_END"], out, re.M | re.I)][1:]
	late = max(a for a, _ in t) > 20000
	print("%s: %d steps, %d rooms, %s, %s. Drawing: %d T at most%s" % (name, len(want), visited,
		"all equal" if bad is None else "DIFFERENT at step %d: model %s, game %s" % (bad, want[max(0, bad - 1):bad + 2], got[max(0, bad - 1):bad + 2]),
		"game won" if won else "NOT WON (%d steps drawn)" % len(got), max(b for _, b in t), ", TOO LATE" if late else ""))
	failed |= bad is not None or late or not won
sys.exit(failed)
