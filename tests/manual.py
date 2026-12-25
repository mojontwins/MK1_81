#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Follows the tutorial of docs/manual.md to the letter, and wins the game it makes.

  Z88DK=/path tests/manual.py zx81.rom
"""
import os, re, shutil, subprocess, sys, tempfile

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if len(sys.argv) != 2: sys.exit(__doc__)
d = tempfile.mkdtemp() + "/mygame"
shutil.copytree(TOP + "/src", d)
steps = re.findall(r"^```(\w+/[\w.]+)\n(.*?)^```$", open(TOP + "/docs/manual.md").read(), re.M | re.S)
assert [s[0] for s in steps] == ["map/mapa.txt", "enems/enems.txt", "dev/config.h"]
for name, text in steps:
	if name == "dev/config.h":
		c = open(d + "/" + name).read()
		for k, v in re.findall(r"#define (\w+)\s+(\d+)", text):
			c, n = re.subn(r"^#define %s\s+\d+" % k, "#define %s %s" % (k, v), c, flags=re.M)
			assert n == 1, k
		text = c
	open(d + "/" + name, "w").write(text)
for option in "", "JUMP_DOWN_PLATFORM":
	if option:
		c = open(d + "/dev/config.h").read()
		assert "//#define " + option in c
		open(d + "/dev/config.h", "w").write(c.replace("//#define " + option, "#define " + option))
	subprocess.run([d + "/comp.sh"], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
	r = subprocess.run([TOP + "/tools/emu/solve", sys.argv[1], d] + ("- O P M OM PM A".split() if option else []), stdout=subprocess.PIPE, text=True)
	print("Manual%s: %s" % (option and " with " + option, r.stdout.strip().split("\n")[-1]))
	if r.returncode: sys.exit(r.stdout)
