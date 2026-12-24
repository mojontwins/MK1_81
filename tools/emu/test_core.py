#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Plays src/game.p in the emulator and checks it against a model of the player.

  gcc -O2 -w -o zx81 zx81.c z80.c
  ./test_core.py zx81.rom

A route through every room of the map is searched with the model (engine.h, move and
flick_screen, written again in Python). The same keys are then played in the game.
Both must be in the same cell of the same room in every step, at 50 and 60 Hz, and
drawing must end before the picture starts. Build src/ first.
Change the model when you change the movement in engine.h.
"""
import os, re, subprocess, sys
from collections import deque

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "..", "src")
if len(sys.argv) != 2: sys.exit(__doc__)

text = re.sub(r"//.*", "", open(SRC + "/dev/config.h").read())
D = {k: int(v) for k, v in re.findall(r"^#define\s+(\w+)\s+(\d+)\s*$", text, re.M)}
BEH = [int(x) for x in re.search(r"comportamiento_tiles\s*\[\]\s*=\s*\{(.*?)\}", text, re.S)[1].split(",")]
W, H, RH = D["MAP_W"], D["MAP_H"], D["ROOM_H"]
MAXY = RH * 4 - 4
tiles = [int(c, 32) for l in open(SRC + "/map/mapa.txt") for c in l.split(";")[0] if c.isalnum()]


def attr(n, x, y):
	if not (0 <= x < 8 and 0 <= y < RH): return 0
	return BEH[tiles[(n // W * RH + y) * W * 8 + n % W * 8 + x]]


def step(s, keys):
	n, x, y, vx, vy, jumping, count, ground = s
	gx, gy = x >> 6, y >> 6
	feet = gy + 3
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
		if (attr(n, a, c) | attr(n, b, c)) & 8: vy, count, y = 0, D["PLAYER_JUMP_STEPS"], (c + 1) * 256
	else:
		if gy & 3:
			c = (gy + 3) >> 2
			r = attr(n, a, c) | attr(n, b, c)
			if r & 8 or (r & 4 and feet >> 2 < c): gy = (c - 1) * 4
		if gy & 3 == 0:
			c = (gy >> 2) + 1
			if (attr(n, a, c) | attr(n, b, c)) & 12 or (c == RH and n // W == H - 1): ground, vy, y = 1, 0, gy * 64
	gy = y >> 6
	if "O" in keys: vx = max(vx - D["PLAYER_AX"], -D["PLAYER_MAX_VX"])
	elif "P" in keys: vx = min(vx + D["PLAYER_AX"], D["PLAYER_MAX_VX"])
	elif vx > 0: vx = max(0, vx - D["PLAYER_RX"])
	else: vx = min(0, vx + D["PLAYER_RX"])
	x = max(0, min(x + vx, 28 * 64))
	gx = x >> 6
	if vx:
		c = (gx + 1) >> 2 if vx < 0 else (gx + 2) >> 2
		if (attr(n, c, gy >> 2) | attr(n, c, (gy + 3) >> 2)) & 8:
			x = (c * 4 + 3 if vx < 0 else c * 4 - 3) * 64
			vx = 0
			gx = x >> 6
	hit = attr(n, (gx + 2) >> 2, (gy + 2) >> 2) & 1
	if x == 0 and vx < 0 and n % W: n, x = n - 1, 28 * 64
	elif x == 28 * 64 and vx > 0 and n % W < W - 1: n, x = n + 1, 0
	if y == 0 and vy < 0:
		if n >= W: n, y, vy = n - W, MAXY * 64, -D["PLAYER_MAX_VY_SALTANDO"]
		else: vy = 0
	elif y == MAXY * 64 and vy > 0 and n // W < H - 1: n, y = n + W, 0
	return (n, x, y, vx, vy, jumping, count, ground), hit


def route(start, wanted):
	"""Shortest keys to land in any of the wanted rooms without being hit"""
	todo, seen = deque([start]), {start: None}
	while todo:
		s = todo.popleft()
		if s[0] in wanted and s[7]:
			keys = []
			while seen[s]:
				s, k = seen[s]
				keys.append(k)
			return keys[::-1]
		for k in ("", "P", "O", "M", "PM", "OM"):
			t, hit = step(s, k)
			if not hit and t not in seen:
				seen[t] = (s, k)
				todo.append(t)
	return None


s = (D["SCR_INICIO"], D["PLAYER_INI_X"] * 256, D["PLAYER_INI_Y"] * 256, 0, 0, 0, 0, 1)
for _ in range(20): s, _hit = step(s, "")
keys, want, left = [], [], set(range(W * H)) - {s[0]}
while left:
	r = route(s, left)
	if r is None: sys.exit("The model finds no way into rooms %s" % sorted(left))
	for k in r:
		s, _hit = step(s, k)
		want.append((s[1] >> 6, s[2] >> 6, s[0]))
	keys += r
	left.discard(s[0])

sym = {}
for l in open(SRC + "/dev/game.map"):
	g = re.match(r"(\w+)\s+=\s+([0-9A-F]{4,})", l)
	if g: sym[g[1].upper()] = g[2][-4:]

failed = False
for name, opt in (("50 Hz", []), ("60 Hz", ["-ntsc"])):
	base = [HERE + "/zx81", sys.argv[1], SRC + "/game.p", str(500 + len(keys) * 5), "-from", "300", "-k", "120-126:M", "-r", ",".join(keys)] + opt
	run = lambda a: subprocess.run(base + a, capture_output=True, text=True).stdout
	out = run(["-m", sym["_UPD_BEGIN"], "-t", sym["_GPX"], "-t", sym["_GPY"], "-t", sym["_N_PANT"]])
	got = [tuple(int(v) & 255 for v in re.findall(r"=(\d+)", l)) for l in out.splitlines() if re.match(r"f\d+ ", l)][1:len(want) + 1]
	bad = next((i for i, (a, b) in enumerate(zip(want, got)) if a != b), None if len(got) == len(want) else len(got))
	if "IY changed" in out: print("IY was changed: the display needs it"); failed = True
	out = run(["-v", "-m", sym["_UPD_BEGIN"], "-m", sym["_UPD_END"]])
	t = [(int(a), int(b)) for a, b in re.findall(r"^%s .*since-prev (\d+) user-since-prev (\d+)" % sym["_UPD_END"], out, re.M | re.I)][1:]
	late = max(a for a, _ in t) > 20000
	print("%s: %d steps through %d rooms, %s. Drawing: %d T at most%s" % (name, len(want), W * H,
		"all equal" if bad is None else "DIFFERENT at step %d: model %s, game %s" % (bad, want[bad], got[bad:bad + 1]),
		max(b for _, b in t), ", TOO LATE" if late else ""))
	failed |= bad is not None or late
sys.exit(failed)
