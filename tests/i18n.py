#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""The texts of Churrera '81 that are not in Spanish (app/src/i18n_es.cpp), and
the translations of texts that are no longer there.

  tests/i18n.py [MSC4]
"""
import glob, json, os, re, subprocess, sys, tempfile

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MSC4 = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else TOP + "/src/utils/msc4"
LIT = r'"(?:[^"\\]|\\.)*"'
SKIP = ("English", "Español")		# Always like this
LITS = r"(?:%s\s*)+" % LIT
join = lambda s: "".join(x[1:-1] for x in re.findall(LIT, s))
texts = {}							# Text, as in the code: where it is


def add(t, where):
	if t not in SKIP and len(t) > 1 and re.search("[A-Za-z]", re.sub(r"@\S*|\\.|%\w", "", t)): texts.setdefault(t, where)


# What is wrapped, the tables, the menus and the tree
TABLES = "names helps toolNames toolTips colourNames colourTips opList side top KINDS".split()
for f in sorted(glob.glob(TOP + "/app/src/*.cpp")):
	name = os.path.basename(f)
	if name.startswith("i18n"): continue
	s = open(f, encoding="utf-8").read()
	for m in re.finditer(r"\btr \(\s*(%s)" % LITS, s): add(join(m[1]), name)
	# The other side of tr (a ? "x" : "y")
	for m in re.finditer(r"\btr \([^\"();]*\? *(%s)\s*:\s*(%s)\)" % (LITS, LITS), s): add(join(m[1]), name); add(join(m[2]), name)
	for m in re.finditer(r"static const [^=]*?\b(%s) \[\] = \{(.*?)\};\n" % "|".join(TABLES), s, re.S):
		for l in re.findall(LIT, m[2]): add(l[1:-1], name)
	if name == "main.cpp":
		for part in ("Configuration", "Engine"): add(part, name)		# In a ? :
		for m in re.finditer(r"\badd \((%s)(?:, (%s))?" % (LIT, LIT), s):
			for l in (m[1], m[2]):
				for part in (l or '""')[1:-1].split("/"): add(part, name)

# The configuration: names of the pages, hints and comments. As Config::parse ()
L = open(TOP + "/src/dev/config.h", encoding="utf-8").read().split("\n")
rule = lambda i, c: 0 <= i < len(L) and re.fullmatch(r"// %s{4,}" % re.escape(c), L[i])
hint, i = "", 0
while i < len(L):
	l = L[i]
	if (l.startswith("// ") and rule(i + 1, "-")) or (rule(i - 1, "=") and rule(i + 1, "=")):
		t = re.sub(r"^[IVX]+\. ", "", l[3:])
		t, _, hint = t.partition(". ")
		add(re.sub(" configuration$", "", t), "config.h")
		i += 2
		continue
	m = re.match(r"(?://)?#define +\S+(.*)", l)
	if m:
		if "//" in m[1]: add(m[1].split("//", 1)[1].strip(), "config.h")
		if hint: add(hint, "config.h")
		hint = ""
	elif l.startswith("// ") and not rule(i, "=") and not rule(i, "-"): hint += (" " if hint else "") + l[3:]
	elif not l.strip(): hint = ""
	i += 1

# What msc4 says of its language
T = tempfile.mkdtemp() + "/g.json"
subprocess.run([MSC4, "v=3", "target=zx81", "grammar=" + T], check=True, stdout=subprocess.DEVNULL)
def helps(x):
	if isinstance(x, dict):
		if "help" in x: add(x["help"].replace("\\", "\\\\").replace('"', '\\"'), "msc4")
		for v in x.values(): helps(v)
	elif isinstance(x, list):
		for v in x: helps(v)
helps(json.load(open(T)))

es = {}
s = open(TOP + "/app/src/i18n_es.cpp", encoding="utf-8").read()
bad = 0
for m in re.finditer(r"\{\s*(%s),\s*(%s)\}" % (LITS, LITS), s):
	a, b = join(m[1]), join(m[2])
	if a in es: print("Twice: " + a); bad += 1
	es[a] = b
	# What printf and the menus take out of it
	for what in (r"%[-\d]*[a-z%]|%\d", r"@[-+]?\d*(?:<->|->|<-)", "/", r"^(?:@[A-Za-z]\d?)*@\.|^@b"):
		if sorted(re.findall(what, a)) != sorted(re.findall(what, b)): print("Not the same %s: %s" % (what, a)); bad += 1
for t, where in texts.items():
	if t not in es: print("%s: %s" % (where, t)); bad += 1
for t in es:
	if t not in texts: print("No longer there: " + t); bad += 1
if bad: sys.exit("i18n.py: %d" % bad)
print("Spanish: %d texts" % len(es))
