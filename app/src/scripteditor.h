// scripteditor.h - The script editor: the Script asset's page
// Copyleft 2026 The Mojon Twins
//
// The editor (highlighting, nesting marks in the margin, completion, moving
// by clause and section), the screen the code under the cursor is about
// (click a tile: its "x, y" goes into the script), the tileset (click: its
// number), an outline and a list of the flags, and a check with
// msc4 in the background.
//
// The language comes from msc4 itself (msc4 v=3 target=zx81 grammar=file), so the
// editor knows what msc4 takes.
//
// The script stays open (and its changes) when the page is left: the app
// saves it with the configuration (scriptSave) and forgets it when the
// project closes (scriptForget).

#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

// What the editor shows of the game
struct ScriptMap {
	struct Hotspot { int x = 0, y = 0, type = 0; };
	struct Enemy { int type, x, y, x2, y2; };
	int mapW = 0, mapH = 0, scrW = 8, scrH = 12;	// In rooms, and tiles
	std::vector<int> tiles;				// By rows, of the whole map
	std::vector<Hotspot> hotspots;		// One per room
	std::vector<std::vector<Enemy>> enemies;
	std::vector<int> behs;				// One per tile
	std::vector<std::vector<unsigned char>> pixels;	// Of each tile, 32 x 32: 1 is black
	int screens () const { return mapW * mapH; }
	int tile (int x, int y) const { size_t i = (size_t) y * mapW * scrW + x; return i < tiles.size () ? tiles [i] : 0; }
	int behOf (int t) const { return t >= 0 && t < (int) behs.size () ? behs [t] : 0; }
};

struct ScriptContext {
	std::string scriptFile;				// the .spt
	std::string relName;				// its name in the project (for the page)
	ScriptMap map;
	std::string toolsDir;				// where msc4 is
	int maxFlags = 32;
	std::vector<std::pair<int, std::string>> behaviours;
	// How it looks (the app's settings)
	bool dark = false;
	int font = 4, fontBold = 5, fontItalic = 6, fontSize = 14;	// FL_COURIER...
	std::function<void ()> onDirtyChange;	// the title shows "*"
};

// Fills the area with the editor (in the current group: call it between
// begin () and end ()). The page's widgets are the caller's: when they are
// gone, call scriptPageClosed.
void scriptPageCreate (const ScriptContext &c, int x, int y, int w, int h);
// Asks msc4 for its grammar in the background (the script page needs it):
// when a project with a script opens
void scriptPreload (const std::string &toolsDir);
void scriptPageClosed ();

// To a line, from 1
void scriptGoto (int line);

bool scriptDirty ();
// Saves the script if it has changes; false (and err) if it can't
bool scriptSave (std::string &err);
// The project closes: the script is forgotten (save it first)
void scriptForget ();
