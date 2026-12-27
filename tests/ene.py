#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""The map and enemies of games/tower as Aportador and Ponedor write them (.apor, and .map and
.ene with hotspots of 2 and 3 bytes) have to give the same rooms as the .txt files.

  tests/ene.py          Build games/tower first
"""
import os, subprocess, sys, tempfile

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
G, T, W, H = TOP + "/games/tower/", tempfile.mkdtemp() + "/", 3, 6
tiles = "".join(c for l in open(G + "map/mapa.txt") for c in l.split(";")[0] if c.isalnum())
open(T + "t.map", "wb").write(bytes(int(c, 36) for c in tiles))
enems, hot, n = [[] for _ in range(W * H)], [(0, 0, 0)] * (W * H), 0
for l in open(G + "enems/enems.txt"):
	w = l.split(";")[0].split()
	if not w: continue
	if w[0] == "room": n = int(w[1])
	elif w[0] == "enemy": enems[n].append([int(x) for x in w[1:6]] + [{"4": 1, "2": 2}.get("".join(w[6:]), 4), 0, 0])
	else: hot[n] = (int(w[1]), int(w[2]), {"object": 1, "key": 2, "refill": 3}[w[0]])
want = open(G + "dev/rooms.bin", "rb").read()
for size in 2, 3:
	d = bytes(256) + bytes([W, H, 8, 12, 3])
	for e in enems: d += b"".join(map(bytes, e + [[0] * 8] * (3 - len(e))))
	for x, y, t in hot: d += bytes([x * 16 + y, t] if size == 2 else [x, y, t])
	open(T + "t.ene", "wb").write(d)
	subprocess.run([TOP + "/src/utils/linux/rooms81", T + "t.map", T + "t.ene", T + "o.bin", T + "o.h", G + "dev/config.h"], check=True, stdout=subprocess.DEVNULL)
	if open(T + "o.bin", "rb").read() != want: sys.exit("ene.py: hotspots of %d bytes: not the same rooms" % size)
# And a project of Aportador
import json
flat = [int(c, 36) for c in tiles]
j = {"aportador": 1, "tile": {"w": 32, "h": 32}, "screen": {"w": 8, "h": 12}, "map": {"w": W, "h": H, "rows": [flat[i:i + W * 8] for i in range(0, len(flat), W * 8)]},
	"behaviours": [], "screens": [{"hotspot": list(h), "enemies": e} for h, e in zip(hot, enems)], "tilesets": [{"name": "a \"b\" }]", "double_width": False, "png": "QUJD"}], "exports": {}}
for indent in None, 1:
	open(T + "t.apor", "w").write(json.dumps(j, indent=indent))
	subprocess.run([TOP + "/src/utils/linux/rooms81", T + "t.apor", "-", T + "o.bin", T + "o.h", G + "dev/config.h"], check=True, stdout=subprocess.DEVNULL)
	if open(T + "o.bin", "rb").read() != want: sys.exit("ene.py: .apor: not the same rooms")
# With speed 0, an enemy stays where it starts
def rooms_with(e):
	k = next(r for r in j["screens"] if r["enemies"])
	k["enemies"][0] = e
	open(T + "t.apor", "w").write(json.dumps(j))
	subprocess.run([TOP + "/src/utils/linux/rooms81", T + "t.apor", "-", T + "o.bin", T + "o.h", G + "dev/config.h"], check=True, stdout=subprocess.DEVNULL)
	return open(T + "o.bin", "rb").read()
if rooms_with([1, 2, 3, 5, 3, 0, 0, 0]) != rooms_with([1, 2, 3, 2, 3, 4, 0, 0]): sys.exit("ene.py: speed 0 is not static")
print(".apor, .map and .ene files are read right")
