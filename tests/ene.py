#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""The map and enemies of games/tower as Aportador and Ponedor write them (.map and .ene, with
hotspots of 2 and 3 bytes) have to give the same rooms as the .txt files.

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
	elif w[0] == "enemy": enems[n].append([int(x) for x in w[1:6]] + [1 if w[6:] == ["2"] else 2, 0, 0])
	else: hot[n] = (int(w[1]), int(w[2]), {"object": 1, "key": 2, "refill": 3}[w[0]])
want = open(G + "dev/rooms.bin", "rb").read()
for size in 2, 3:
	d = bytes(256) + bytes([W, H, 8, 12, 3])
	for e in enems: d += b"".join(map(bytes, e + [[0] * 8] * (3 - len(e))))
	for x, y, t in hot: d += bytes([x * 16 + y, t] if size == 2 else [x, y, t])
	open(T + "t.ene", "wb").write(d)
	subprocess.run([TOP + "/src/utils/linux/rooms81", T + "t.map", T + "t.ene", T + "o.bin", T + "o.h", G + "dev/config.h"], check=True, stdout=subprocess.DEVNULL)
	if open(T + "o.bin", "rb").read() != want: sys.exit("ene.py: hotspots of %d bytes: not the same rooms" % size)
print(".map and .ene files are read right")
