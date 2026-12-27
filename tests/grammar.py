#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Everything msc4 says it takes (grammar=, for the script editor) has to compile.

  tests/grammar.py [MSC4]
"""
import json, os, re, subprocess, sys, tempfile

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MSC4 = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else TOP + "/src/utils/msc4"
T = tempfile.mkdtemp() + "/"
subprocess.run([MSC4, "v=3", "target=zx81", "grammar=" + T + "g.json"], check=True, stdout=subprocess.DEVNULL)
g = json.load(open(T + "g.json"))


def fill(syntax):
	"""The arguments, in small letters, to something that makes sense"""
	s = syntax.replace('"..."', '"HELLO"')
	return re.sub(r"\b[a-z][a-z0-9]*\b", lambda m: "one" if m[0] == "name" else "1", s)


def check(what, script):
	open(T + "s.spt", "w").write(script)
	r = subprocess.run([MSC4, "in=s.spt", "v=3", "target=zx81", "interpreter=msc.h", "text=t.bin"], cwd=T, capture_output=True, text=True)
	if r.returncode or "rror" in r.stdout or "rong" in r.stdout: sys.exit("grammar.py: %s\n%s\n%s" % (what, script, r.stdout))
	return open(T + "msc.h").read()


SEC = "PRESS FIRE AT ANY\n\t%s\n\tTHEN\n\t\t%s\n\tEND\nEND\n"
SUB = "SUB one\n\tIF TRUE\n\tTHEN\n\t\tSHOW\n\tEND\nEND\n"
n = 0
seen = set()
for e in g["sections"]: check(e["syntax"], fill(e["syntax"]) + "\n\tIF TRUE\n\tTHEN\n\t\tSHOW\n\tEND\nEND\n" + (SEC % ("IF TRUE", "CALL one") if "SUB" in e["syntax"] else "")); n += 1
for e in g["directives"]: check(e["syntax"], fill(e["syntax"]) + "\n" + SEC % ("IF TRUE", "SHOW")); n += 1
for e in g["conditions"]: seen.add(check(e["syntax"], SEC % (fill(e["syntax"]), "SHOW")).split("#asm")[1]); n += 1
if len(seen) < len(g["conditions"]) - 2: sys.exit("grammar.py: several conditions make the same code")	# > and <= are < and >= the other way
for e in g["commands"]:
	c = fill(e["syntax"])
	if c == "DECOS": c += "\n\t\t\t1, 2, 3\n\t\tEND"
	check(e["syntax"], (SUB if "CALL" in c else "") + ("ITEM SLOT = 2\n" if "ITEM" in c else "") + SEC % ("IF TRUE", c)); n += 1
for e in g["expressions"]: check(e["syntax"], SEC % ("IF $1 = " + fill(e["syntax"]), "SHOW")); n += 1
for v in g["variables"]:
	check(v["name"], SEC % ("IF %s = 1" % v["name"], "%s = 1" % v["name"] if v["writable"] else "SHOW")); n += 1
print("The %d things in the grammar of msc4 compile" % n)
