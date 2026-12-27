// pages.h - The pages of the project tree, but for the tiles and sprites,
// which are in gfxeditor.h
// Copyleft 2026 The Mojon Twins

#pragma once

#include "gfx.h"
#include "project.h"

#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Int_Input.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Text_Display.H>
#include <FL/Fl_Text_Editor.H>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Fl_Text_Display and Fl_Text_Editor, right also where the letters are not a
// whole number of pixels wide, as in Windows with the screen at 150%
template <class B> class Code : public B {
public:
	Code (int x, int y, int w, int h) : B (x, y, w, h) {}
	void draw () override;
};

// A page of config.h
class SettingsPage : public Fl_Group {
public:
	SettingsPage (int x, int y, int w, int h);
	// mapOpen: the size of the map can't be changed, because Aportador has it
	void set (Config *c, int page, bool mapOpen);
	std::function<void ()> onChange;
	void resize (int x, int y, int w, int h) override;
private:
	Config *cfg = nullptr;
	int page = 0;
	bool mapOpen = false;
	Fl_Box *title;
	Fl_Scroll *scroll;
	void fill ();
	static void again (void *p);
};

// What the tiles do
class BehavioursPage : public Fl_Group {
public:
	BehavioursPage (int x, int y, int w, int h);
	void set (Config *c, const std::vector<Cell> &tiles);
	std::function<void ()> onChange;
	std::function<void (const std::string &)> onStatus;
	struct View;
private:
	Fl_Button *kinds [7];
	Fl_Int_Input *other;
	Fl_Scroll *scroll;
	View *view;
	void choose (int kind);
};

// A look at the map. It is edited with Aportador
class MapPage : public Fl_Group {
public:
	MapPage (int x, int y, int w, int h);
	void set (const Map *m, const Config *c, const std::vector<Cell> &tiles, const std::string &error, bool open);
	std::function<void (bool enemies)> onEdit;
	struct View;
private:
	Fl_Button *edit [2];
	Fl_Box *text;
	View *view;
};

// The 16K. With a click it calls its callback
class MemoryBar : public Fl_Widget {
public:
	MemoryBar (int x, int y, int w, int h) : Fl_Widget (x, y, w, h) {}
	Memory memory;
	bool legend = false;				// Under the bar, what is what
protected:
	void draw () override;
	int handle (int e) override;
};

class BuildPage : public Fl_Group {
public:
	BuildPage (int x, int y, int w, int h);
	void clear ();
	void add (const std::string &text);
	void busy (bool b);
	MemoryBar *bar;
	enum What { BUILD, BUILD_RUN, RUN, STOP };
	std::function<void (int)> onButton;
private:
	Fl_Button *buttons [4];
	Code<Fl_Text_Display> *out;
};

// The text files: code, script and, for now, the screens
class TextPage : public Fl_Group {
public:
	TextPage (int x, int y, int w, int h);
	~TextPage ();
	void closeAll ();
	bool open (const std::string &file, std::string &err);
	bool dirty () const;
	bool conflict () const;
	bool save (std::string &err);		// All of them
	void checkOutside ();
	std::function<void ()> onChange;
private:
	struct Doc {
		std::string file, saved;
		bool crlf = false;
		Fl_Text_Buffer buffer;
		int top = 1, cursor = 0;
		TextPage *page;
	};
	std::vector<std::unique_ptr<Doc>> docs;
	Doc *now = nullptr;
	Fl_Box *title;
	Code<Fl_Text_Editor> *editor;
	static void modified (int, int ins, int del, int, const char *, void *p);
};
