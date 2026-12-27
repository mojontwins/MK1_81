// screeneditor.h - The editor of full screens: the title and the ending
// Copyleft 2026 The Mojon Twins

#pragma once

#include "gfx.h"
#include "gfxeditor.h"

#include <FL/Fl_Group.H>
#include <functional>
#include <string>

class ScreenEditor : public Fl_Group {
public:
	enum { TITLE = 0, ENDING = 1 };
	enum Tool { CHARACTERS, PAINT, TEXT, SELECT, FILL };

	ScreenEditor (int x, int y, int w, int h);
	~ScreenEditor ();

	// The folder of a game: gfx/title.txt and gfx/ending.txt. What can't be read
	// is told in its page
	void open (const std::string &folder);
	bool dirty () const;
	bool conflict () const;
	bool save (std::string &err);
	void checkOutside ();

	void screen (int which);
	int screen () const;
	void tool (Tool t);
	void colour (int c);				// A Dot. It also goes to PAINT

	void undo ();
	void redo ();
	void copy ();						// What is selected
	void paste ();						// It follows the mouse until a click
	void apply (GfxEditor::Op op);		// To what is selected, or to everything
	bool exportPng (const std::string &file, std::string &err);
	bool importPng (const std::string &file, std::string &err);

	std::function<void ()> onChange;
	std::function<void (const std::string &)> onStatus;

	struct Impl;
private:
	Impl *d;
};
