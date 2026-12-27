// gfx_test.cpp - Tests of gfx.cpp. Give it .txt files of tiles or sprites
// Copyleft 2026 The Mojon Twins

#include "../src/gfx.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>

static int failed = 0;
#define CHECK(c) do { if (!(c)) { printf ("line %d: %s\n", __LINE__, #c); failed ++; } } while (0)

int main (int argc, char **argv) {
	// Every character made of dots, and back
	std::set<int> looks;
	int n = 0;
	for (int c = 0; c < 256; c ++) {
		int d [4];
		if (!charToDots (c, d)) continue;
		n ++;
		int b = dotsToChar (d);
		CHECK (b == c || (c == 0x88 && b == 0x08));
		looks.insert (b);
		// What the font has there: a black dot is all black, a white one all white, a grey one half
		for (int i = 0; i < 4; i ++) {
			int k = 0;
			for (int p = 0; p < 16; p ++) k += charPixel (c, (i & 1) * 4 + p % 4, (i >> 1) * 4 + p / 4);
			CHECK (k == (d [i] == BLACK ? 16 : d [i] == WHITE ? 0 : 8));
		}
	}
	CHECK (n == 22 && looks.size () == 21);

	// Painting: any dot, any colour, over any character
	for (int c = 0; c < 256; c ++) {
		if (!goodCode (c)) continue;
		int before [4];
		bool wasDots = charToDots (c, before);
		for (int i = 0; i < 4; i ++) for (int k = 0; k < 3; k ++) {
			int r = paintDot (c, i, k), d [4];
			CHECK (r >= 0 && charToDots (r, d) && d [i] == k);
			CHECK (paintDot (r, i, k) == r);
			if (!wasDots) continue;
			bool grey = k == GREY;
			for (int j : before) grey |= j == GREY;
			for (int j = 0; j < 4; j ++) if (j != i && (!grey || ((j ^ i) & 2 && before [j] == before [j ^ 1]))) CHECK (d [j] == before [j]);
		}
	}

	// Every combination of black and white
	for (int v = 0; v < 16; v ++) {
		int d [4] = {v & 1, v >> 1 & 1, v >> 2 & 1, v >> 3 & 1}, c = 0x80;
		for (int i = 0; i < 4; i ++) c = paintDot (c, i, d [i]);
		CHECK (c == dotsToChar (d));
	}

	// Twice is the same
	srand (81);
	for (int t = 0; t < 2000; t ++) {
		Cell c, o;
		for (auto &b : c) b = (uint8_t) (rand () % 11 | (rand () & 1) << 7);
		for (auto &b : c) if (b == 0x88) b = 0x08;
		o = c;
		CHECK (flipHorizontal (c) == 0); CHECK (flipHorizontal (c) == 0 && c == o);
		CHECK (flipVertical (c) == 0); CHECK (flipVertical (c) == 0 && c == o);
		invert (c); invert (c); CHECK (c == o);
		shift (c, 1, 3); shift (c, -1, 1); CHECK (c == o);
	}
	Cell p = filled (0x10);
	CHECK (flipHorizontal (p) == 0 && p == filled (0x11));
	p = filled (0x26 + 5);						// F has no mirror image
	CHECK (flipHorizontal (p) == 16 && p == filled (0x2B));

	// Files: what is not touched stays as it is
	for (int i = 1; i < argc; i ++) {
		std::ifstream f (argv [i], std::ios::binary);
		std::string s ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char> ()), err;
		GfxFile g;
		CHECK (g.load (argv [i], err));
		CHECK (g.text () == s);
		GfxFile h = g;
		h.cells [1][5] = 0x88;
		h.cells.push_back (filled (0x26));
		std::string t = h.text ();
		int diff = 0;
		for (size_t k = 0; k < s.size (); k ++) diff += s [k] != t [k];
		CHECK (diff > 0 && diff <= 2 && t.size () > s.size ());
		GfxFile j;
		CHECK (j.parse (t, err) && j.cells == h.cells && j.text () == t);
		h.cells.resize (g.cells.size () - 1);
		CHECK (j.parse (h.text (), err) && j.cells == h.cells);
		CHECK (h.saveAs ("/tmp/gfx_test.txt", err) && j.load ("/tmp/gfx_test.txt", err) && j.cells == h.cells);
	}
	GfxFile g;
	std::string err;
	CHECK (!g.parse ("00000000\n00000000\n\n", err) && err == "line 3: a strip needs 4 rows");
	CHECK (!g.parse ("00000040\n", err));
	CHECK (!g.parse ("0000004\n", err));
	CHECK (g.parse ("", err) && g.cells.empty ());

	// Full screens
	ScreenFile f, q;
	std::string t = "; Hello\r\n";
	for (int i = 0; i < 24; i ++) { for (int j = 0; j < 32; j ++) t += i == 5 && j == 3 ? "A6" : "80"; t += "\r\n"; }
	CHECK (f.parse (t, err) && f.text () == t && f.cells [5 * 32 + 3] == 0xA6);
	CHECK (q.parse (f.text (), err) && q.cells == f.cells);
	CHECK (!q.parse (t + "80", err) && !q.parse ("zz", err) && !q.parse (t.substr (0, 300), err));
	CHECK (charFromAscii ('a') == 0x26 && charFromAscii ('Z') == 0x3F && charFromAscii ('9') == 0x25 && charFromAscii (' ') == 0);
	CHECK (charFromAscii ('"') == 0x0B && charFromAscii ('$') == 0x0D && charFromAscii ('(') == 0x10 && charFromAscii ('.') == 0x1B && charFromAscii ('-') == 0x16);
	CHECK (charFromAscii ('#') < 0 && charFromAscii ('!') < 0 && charFromAscii (1) < 0);
	for (int c = 0; c < 256; c ++) for (int v = 0; v < 2; v ++) {
		int m = mirrorChar (c, v);
		CHECK (m < 0 || mirrorChar (m, v) == c || c == 0x88 || c == 0x08);
	}
	printf (failed ? "%d FAILED\n" : "gfx: all right\n", failed);
	return failed > 0;
}
