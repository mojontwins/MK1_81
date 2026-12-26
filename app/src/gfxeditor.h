// gfxeditor.h - The editor of tiles and sprites: a group of widgets
// Copyleft 2026 The Mojon Twins
//
// On the left, all the cells of the file. In the middle, the one being
// edited, with characters (from the palette, on the right) or with dots.
// Under the palette, how it looks in the game.

#pragma once

#include "gfx.h"

#include <FL/Fl_Group.H>
#include <functional>
#include <map>
#include <string>

class GfxEditor : public Fl_Group {
public:
	enum { TILES = 0, SPRITES = 1 };
	enum Tool { CHARACTERS, PAINT };

	GfxEditor (int x, int y, int w, int h);
	~GfxEditor ();

	// The folder of a game: gfx/tiles.txt and gfx/sprites.txt
	bool open (const std::string &folder, std::string &err);
	bool isOpen () const;
	const std::string &folder () const;
	bool dirty () const;
	bool save (std::string &err);
	// Did another program write the files? Reads them again, if nothing would be lost
	void checkOutside ();
	// Is a file with changes here also changed outside?
	bool conflict () const;

	void sheet (int which);				// TILES or SPRITES
	int sheet () const;
	void tool (Tool t);
	void colour (int c);				// A Dot. It also goes to PAINT

	void undo ();
	void redo ();
	void copy ();
	void paste ();
	void addCell ();
	void removeLast ();
	const std::vector<Cell> &cells (int which) const;	// As they are now
	bool exportPng (const std::string &file, std::string &err);
	bool exportPng (int which, const std::string &file, std::string &err);
	bool importPng (const std::string &file, std::string &err);

	enum Op { FLIP_H, FLIP_V, INVERT, LEFT, RIGHT, UP, DOWN, CLEAR };
	void apply (Op op);

	std::function<void ()> onChange;	// Files, changes: for the title and the menus
	std::function<void (const std::string &)> onStatus;

	struct Impl;
private:
	Impl *d;
};
