// project_test.cpp - Tests of project.cpp and unzip.cpp
// Copyleft 2026 The Mojon Twins
//
//   project_test FOLDER_OF_MK1_81 FOLDER_FOR_THE_TESTS

#include "../src/files.h"
#include "../src/project.h"
#include "../src/unzip.h"

#include <cstdio>
#include <cstdlib>

static std::string err;
#define CHECK(x) do { if (!(x)) { printf ("project_test: line %d: %s (%s)\n", __LINE__, #x, err.c_str ()); exit (1); } } while (0)

static std::string get (const std::string &f) { std::string t; CHECK (readFile (f, t)); return t; }

int main (int argc, char **argv) {
	if (argc < 3) return 1;
	std::string top = argv [1], tmp = argv [2];

	for (std::string g : {"/src", "/games/coins", "/games/lamp", "/games/tower"}) {
		Config c;
		CHECK (c.load (top + g + "/dev/config.h", err));
		CHECK (!c.dirty () && c.pages.size () >= 10 && c.behaviours.size () == 32);
		CHECK (c.number ("ROOM_H") == 12);

		// Everything on and off, and back: the same text
		auto items = c.items;
		for (size_t i = 0; i < items.size (); i ++) c.set ((int) i, !items [i].on, items [i].value);
		CHECK (c.dirty ());
		for (size_t i = 0; i < items.size (); i ++) c.set ((int) i, items [i].on, items [i].value);
		CHECK (!c.dirty ());
		int b = c.behaviours [5];
		c.setBehaviour (5, 64);
		CHECK (c.dirty () && c.behaviours [6] == 1);
		c.setBehaviour (5, b);
		CHECK (!c.dirty ());

		// The map, to a project and back
		Map m, n;
		std::string f = tmp + g;
		CHECK (m.load (top + g, c, err));
		if (m.isApor) continue;
		for (const char *k : {"/map/mapa.txt", "/enems/enems.txt"}) CHECK (makeFolders (f + k) && writeFile (f + k, get (top + g + k), err));
		CHECK (m.load (f, c, err));
		m.setBehaviours (c.behaviours);
		m.setTileset ("not really a PNG");
		CHECK (m.save (err) && !m.changedOutside ());
		CHECK (n.load (f, c, err) && n.isApor && n.w == m.w && n.h == m.h && n.behaviours () == c.behaviours);
		for (int y = 0; y < m.h * 12; y ++) for (int x = 0; x < m.w * 8; x ++) CHECK (m.tile (x, y) == n.tile (x, y));

		// Bigger and back, nothing changes. Smaller, the rest stays in its place
		int w = n.w, h = n.h;
		n.resize (w + 2, h + 1, 16, 8);
		CHECK (n.tile ((w - 1) * 8 + 3, (h - 1) * 16 + 11) == m.tile ((w - 1) * 8 + 3, (h - 1) * 12 + 11));
		CHECK (n.enemies ((h - 1) * (w + 2) + w - 1).size () == m.enemies (h * w - 1).size ());
		CHECK (!n.wouldLose (w, h, 12, 8) && n.wouldLose (w, h, 6, 8));
		n.resize (w, h, 12, 8);
		for (int y = 0; y < m.h * 12; y ++) for (int x = 0; x < m.w * 8; x ++) CHECK (m.tile (x, y) == n.tile (x, y));
		for (int r = 0; r < w * h; r ++) CHECK (m.hotspot (r).type == n.hotspot (r).type && m.enemies (r).size () == n.enemies (r).size ());
	}

	// Wide rooms, and back
	{
		Config c;
		Map m, n;
		std::string f = tmp + "/src";
		CHECK (c.load (top + "/src/dev/config.h", err) && m.load (f, c, err) && n.load (f, c, err));
		c.setRoomW (15);
		CHECK (c.number ("ROOM_W", 8) == 15 && c.dirty ());
		n.resize (m.w, m.h, m.roomH, 15);
		CHECK (n.roomW == 15 && n.tile (15 * (m.w - 1) + 3, 11) == m.tile (8 * (m.w - 1) + 3, 11) && !n.tile (9, 11));
		CHECK (n.save (err));
		Map k;
		CHECK (k.load (f, c, err) && k.roomW == 15 && !k.wouldLose (m.w, m.h, m.roomH, 8));
		k.resize (m.w, m.h, m.roomH, 13);
		CHECK (k.roomW == 15);
		k.resize (m.w, m.h, m.roomH, 8);
		for (int y = 0; y < m.h * m.roomH; y ++) for (int x = 0; x < m.w * 8; x ++) CHECK (m.tile (x, y) == k.tile (x, y));
		c.setRoomW (8);
		CHECK (!c.dirty () && c.number ("ROOM_W", 8) == 8);
	}

	// An old game, with an engine that someone changed
	std::string g = tmp + "/old";
	int n;
	CHECK (newGame (top + "/src", g, err));
	std::string mine = get (g + "/dev/engine.h") + "// Mine";
	CHECK (writeFile (g + "/dev/engine.h", mine, err) && writeFile (g + "/dev/custom.h", "mine", err));
	CHECK (updateEngine (top + "/src", g, n, err) && n == 1);
	CHECK (get (g + "/dev/engine.h") == get (top + "/src/dev/engine.h") && get (g + "/dev/engine.h.old") == mine && get (g + "/dev/custom.h") == "mine");
	CHECK (!fileExists (g + "/comp.bat.old"));
	CHECK (updateEngine (top + "/src", g, n, err) && n == 0);

	CHECK (unzip (top + "/env/z88dk10-orig.zip", tmp + "/z88dk", err));
	CHECK (fileExists (tmp + "/z88dk/bin/zcc.exe") && fileExists (tmp + "/z88dk/lib"));
	printf ("project_test: all right\n");
	return 0;
}
