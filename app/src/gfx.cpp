// gfx.cpp - See gfx.h
// Copyleft 2026 The Mojon Twins

#include "gfx.h"
#include "files.h"
#include "font81.h"
#include "i18n.h"

#include <cctype>
#include <cstdio>
#include <cstring>

// ---------------------------------------------------------------------------
// Characters and dots
// ---------------------------------------------------------------------------

bool charToDots (int code, int dots [4]) {
	int c = code & 0x3F;
	if (!goodCode (code) || c > 10) return false;

	if (c < 8) {
		// Codes 0 to 7: the lower right dot is always white
		for (int i = 0; i < 4; i ++) dots [i] = i < 3 && (c >> i & 1) ? BLACK : WHITE;
	} else {
		dots [0] = dots [1] = c == 9 ? WHITE : GREY;
		dots [2] = dots [3] = c == 10 ? WHITE : GREY;
	}

	if (code & 0x80) {
		for (int i = 0; i < 4; i ++) if (dots [i] != GREY) dots [i] = !dots [i];
	}

	return true;
}

int dotsToChar (const int dots [4]) {
	bool grey = false;
	for (int i = 0; i < 4; i ++) grey |= dots [i] == GREY;

	if (!grey) {
		int c = dots [0] | dots [1] << 1 | dots [2] << 2;
		return dots [3] ? 0x80 | (7 - c) : c;
	}

	if (dots [0] != dots [1] || dots [2] != dots [3]) return -1;
	if (dots [0] == dots [2]) return 0x08;
	if (dots [2] == GREY) return dots [0] == BLACK ? 0x89 : 0x09;
	return dots [2] == BLACK ? 0x8A : 0x0A;
}

int paintDot (int code, int dot, int colour) {
	int d [4];

	// Over a letter: it goes, and leaves its background
	if (!charToDots (code, d)) for (int &i : d) i = code & 0x80 ? BLACK : WHITE;

	bool grey = colour == GREY;
	for (int i : d) grey |= i == GREY;
	if (!grey) {
		d [dot] = colour;
		return dotsToChar (d);
	}

	int half = dot & 2, other = 2 - half;
	if (d [other] != d [other + 1]) {
		// The other half has one dot of each. It takes the colour there was
		// more of in the character. If it was half and half, black
		int black = 0;
		for (int i : d) black += i == BLACK;
		d [other] = d [other + 1] = black >= 2 ? BLACK : WHITE;
	}

	d [half] = d [half + 1] = colour;
	return dotsToChar (d);
}

bool charPixel (int code, int x, int y) {
	return (font81 [code & 0x3F][y] >> (7 - x) & 1) != (code >> 7 & 1);
}

int charFromPixels (const uint8_t rows [8]) {
	for (int inv = 0; inv < 256; inv += 128) for (int c = 0; c < 64; c ++) {
		int y = 0;
		while (y < 8 && (uint8_t) (font81 [c][y] ^ (inv ? 0xFF : 0)) == rows [y]) y ++;
		if (y == 8) return c | inv;
	}
	return -1;
}

// The mirror image of a character, or -1
static int mirror (int code, bool horizontal) {
	int d [4];
	if (charToDots (code, d)) {
		std::swap (d [horizontal ? 1 : 2], d [0]);
		std::swap (d [3], d [horizontal ? 2 : 1]);
		return dotsToChar (d);
	}

	uint8_t rows [8] = {0};
	for (int y = 0; y < 8; y ++) for (int x = 0; x < 8; x ++)
		if (charPixel (code, horizontal ? 7 - x : x, horizontal ? y : 7 - y)) rows [y] |= 0x80 >> x;
	int c = charFromPixels (rows);
	if (c >= 0) return c;

	// Those whose image is another one, but not to the pixel
	if (horizontal) switch (code & 0x3F) {
		case 0x10: return (code & 0x80) | 0x11;		// ( )
		case 0x11: return (code & 0x80) | 0x10;
		case 0x12: return (code & 0x80) | 0x13;		// > <
		case 0x13: return (code & 0x80) | 0x12;
	}
	return -1;
}

static int flip (Cell &c, bool horizontal) {
	Cell o = c;
	int stay = 0;
	for (int i = 0; i < 16; i ++) {
		int from = horizontal ? i ^ 3 : i ^ 12;
		int m = mirror (o [from], horizontal);
		if (m < 0) stay ++;
		c [i] = m < 0 ? o [from] : m;
	}
	return stay;
}

int flipHorizontal (Cell &c) { return flip (c, true); }
int flipVertical (Cell &c) { return flip (c, false); }

void invert (Cell &c) {
	for (auto &b : c) {
		// Grey is the same in both: 08 and 88 look alike, dot by dot
		b ^= 0x80;
	}
}

void shift (Cell &c, int dx, int dy) {
	Cell o = c;
	for (int y = 0; y < 4; y ++) for (int x = 0; x < 4; x ++) c [((y + dy) & 3) * 4 + ((x + dx) & 3)] = o [y * 4 + x];
}

Cell filled (int code) {
	Cell c;
	c.fill ((uint8_t) code);
	return c;
}

// ---------------------------------------------------------------------------
// The file
// ---------------------------------------------------------------------------

static int hexDigit (char c) {
	c = (char) toupper ((unsigned char) c);
	return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

bool GfxFile::parse (const std::string &text, std::string &err) {
	std::vector<Cell> cs;
	std::vector<Line> ls;
	int row = 0, perRow = 0, first = 0, n = 0;
	bool cr = false;
	size_t p = 0;

	auto fail = [&] (const std::string &m) { err = "line " + std::to_string (n) + ": " + m; return false; };
	while (p < text.size ()) {
		size_t e = text.find ('\n', p);
		std::string l = text.substr (p, e == std::string::npos ? std::string::npos : e - p);
		p = e == std::string::npos ? text.size () : e + 1;
		if (!l.empty () && l.back () == '\r') { l.pop_back (); cr = true; }
		n ++;

		size_t end = l.find (';'), a = l.find_first_not_of (" \t");
		if (end == std::string::npos) end = l.size ();
		Line line;
		if (a == std::string::npos || a >= end) {
			if (row) return fail (tr ("a strip needs 4 rows"));
			line.text = l;
			ls.push_back (line);
			continue;
		}

		std::vector<std::array<uint8_t, 4>> groups;
		size_t q = a, last = a;
		while (q < end) {
			std::array<uint8_t, 4> g;
			for (int i = 0; i < 4; i ++, q += 2) {
				int hi = q < end ? hexDigit (l [q]) : -1, lo = q + 1 < end ? hexDigit (l [q + 1]) : -1;
				if (hi < 0 || lo < 0) return fail (tr ("expected groups of 8 hex digits"));
				g [i] = (uint8_t) (hi << 4 | lo);
				if (!goodCode (g [i])) return fail (tr ("a code from 40 to 7F or from C0 is not a character"));
			}
			if (q < end && l [q] != ' ' && l [q] != '\t') return fail (tr ("expected groups of 8 hex digits"));
			groups.push_back (g);
			last = q;
			while (q < end && (l [q] == ' ' || l [q] == '\t')) q ++;
		}

		if (row == 0) {
			first = (int) cs.size ();
			perRow = (int) groups.size ();
			cs.resize (cs.size () + groups.size ());
		} else if ((int) groups.size () != perRow) return fail (tr ("rows of different width"));
		for (int i = 0; i < perRow; i ++) for (int x = 0; x < 4; x ++) cs [first + i][row * 4 + x] = groups [i][x];

		line.first = first;
		line.count = perRow;
		line.row = row;
		line.before = l.substr (0, a);
		line.after = l.substr (last);
		ls.push_back (line);
		row = (row + 1) & 3;
	}
	if (row) return fail (tr ("a strip needs 4 rows"));

	cells = cs;
	lines = ls;
	inLines = cs.size ();
	crlf = cr;
	lastNewline = text.empty () || text.back () == '\n';
	return true;
}

std::string GfxFile::text () const {
	const std::string nl = crlf ? "\r\n" : "\n";
	std::string o;
	auto rowText = [&] (int cell, int row) {
		char b [12];
		const Cell &c = cells [cell];
		snprintf (b, sizeof b, "%02X%02X%02X%02X", c [row * 4], c [row * 4 + 1], c [row * 4 + 2], c [row * 4 + 3]);
		return std::string (b);
	};

	for (size_t i = 0; i < lines.size (); i ++) {
		const Line &l = lines [i];
		if (l.count == 0) o += l.text;
		else {
			// Cells which have been removed leave their place
			std::string t;
			for (int k = l.first; k < l.first + l.count && k < (int) cells.size (); k ++) t += (t.empty () ? "" : " ") + rowText (k, l.row);
			if (t.empty ()) continue;
			o += l.before + t + l.after;
		}
		if (i + 1 < lines.size () || lastNewline) o += nl;
	}

	// The new ones, in strips of 4
	for (size_t f = inLines; f < cells.size (); f += 4) {
		if (!o.empty () && o.back () != '\n') o += nl;
		size_t e = f + 4 < cells.size () ? f + 4 : cells.size ();
		o += nl + "; " + std::to_string (f) + (e > f + 1 ? " to " + std::to_string (e - 1) : "") + nl;
		for (int r = 0; r < 4; r ++) {
			for (size_t k = f; k < e; k ++) o += (k > f ? " " : "") + rowText ((int) k, r);
			o += nl;
		}
	}
	return o;
}

bool GfxFile::load (const std::string &fn, std::string &err) {
	std::string t;
	if (!readFile (fn, t)) { err = tr ("can't open it"); return false; }
	if (!parse (t, err)) return false;
	file = fn;
	return true;
}

bool GfxFile::saveAs (const std::string &fn, std::string &err) {
	std::string t = text ();
	if (!writeFile (fn, t, err)) return false;

	file = fn;
	// The new cells are lines of the file from now on
	std::string e;
	GfxFile again;
	if (again.parse (t, e)) { lines = again.lines; inLines = again.inLines; lastNewline = again.lastNewline; }
	return true;
}

bool GfxFile::save (std::string &err) { return saveAs (file, err); }

// --- A full screen ---------------------------------------------------------------

int mirrorChar (int code, bool vertical) {
	int d [4];
	if (!charToDots (code, d)) return -1;
	int m [4] = {d [1], d [0], d [3], d [2]}, v [4] = {d [2], d [3], d [0], d [1]};
	return dotsToChar (vertical ? v : m);
}

int charFromAscii (int c) {
	static const char *signs = " \1\1\1\1\1\1\1\1\1\1\"\1$:?()><=+-*/;,.";		// \1: these can't be typed
	if (c >= 'a' && c <= 'z') c += 'A' - 'a';
	if (c >= 'A' && c <= 'Z') return 0x26 + c - 'A';
	if (c >= '0' && c <= '9') return 0x1c + c - '0';
	if (c < ' ') return -1;
	const char *p = strchr (signs, c);
	return p ? (int) (p - signs) : -1;
}

bool ScreenFile::parse (const std::string &t, std::string &err) {
	std::vector<std::string> b, a;
	std::array<uint8_t, W * H> c;
	size_t n = 0;
	int high = -1, number = 0;
	std::string l;
	auto line = [&] () {
		number ++;
		bool some = false;
		for (char k : l) {
			if (k == ';') break;
			if (k == ' ' || k == '\t') continue;
			int v = k >= '0' && k <= '9' ? k - '0' : k >= 'A' && k <= 'F' ? k - 'A' + 10 : k >= 'a' && k <= 'f' ? k - 'a' + 10 : -1;
			if (v < 0) { err = tr ("line ") + std::to_string (number) + ": '" + k + tr ("' is not a hex digit"); return false; }
			some = true;
			if (high < 0) { high = v; continue; }
			v |= high << 4;
			high = -1;
			if (!goodCode (v)) { err = tr ("line ") + std::to_string (number) + ": " + tr ("a code from 40 to 7F or from C0 is not a character"); return false; }
			if (n < c.size ()) c [n] = (uint8_t) v;
			n ++;
		}
		if (!some) (n ? a : b).push_back (l);
		return true;
	};
	for (char k : t) {
		if (k == '\r') continue;
		if (k != '\n') { l += k; continue; }
		if (!line ()) return false;
		l.clear ();
	}
	if (!l.empty () && !line ()) return false;
	if (n != c.size () || high >= 0) { err = tr ("it should have 768 characters, and it has ") + std::to_string (n); return false; }
	cells = c; before = b; after = a;
	crlf = t.find ("\r\n") != std::string::npos;
	return true;
}

std::string ScreenFile::text () const {
	std::string t, e = crlf ? "\r\n" : "\n";
	char h [4];
	for (auto &l : before) t += l + e;
	for (int i = 0; i < W * H; i ++) {
		snprintf (h, sizeof h, "%02X", cells [i]);
		t += h;
		if (i % W == W - 1) t += e;
	}
	for (auto &l : after) t += l + e;
	return t;
}

bool ScreenFile::load (const std::string &f, std::string &err) {
	std::string t;
	if (!readFile (f, t)) { err = tr ("can't open it"); return false; }
	if (!parse (t, err)) return false;
	file = f;
	return true;
}

bool ScreenFile::save (std::string &err) { return writeFile (file, text (), err); }
