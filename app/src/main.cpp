// main.cpp - Churrera '81: the companion application of MTE MK1_81
// Copyleft 2026 The Mojon Twins
//
// For now, the editor of tiles and sprites.
//
//   churrera81 [FOLDER OF THE GAME]
//
// And without a window, to use from other programs:
//
//   churrera81 FOLDER --export-png tiles|sprites FILE.png
//   churrera81 FOLDER --import-png tiles|sprites FILE.png

#include "files.h"
#include "gfxeditor.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/Fl_Preferences.H>
#include <FL/Fl_Tooltip.H>
#include <FL/fl_ask.H>
#include <FL/filename.H>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>

static const char *NAME = "Churrera '81";
static Fl_Double_Window *win;
static Fl_Menu_Bar *menu;
static Fl_Box *status;
static GfxEditor *editor;
static Fl_Group *welcome;				// Instead of the editor, until there is a game
static std::string skeleton, samples;	// The folders src and games of MK1_81
static Fl_Preferences prefs (Fl_Preferences::USER_L, "mojontwins.com", "churrera81");

// Without a game there is only the welcome, and the File menu
static void whatToShow () {
	static int before = -1;
	bool open = editor->isOpen ();
	if (open == before) return;
	before = open;
	if (open) { welcome->hide (); editor->show (); } else { editor->hide (); welcome->show (); }
	for (int i = 0; i < menu->size (); i ++) {
		char path [200] = "";
		const Fl_Menu_Item *m = menu->menu () + i;
		if (!m->text || m->submenu () || menu->item_pathname (path, sizeof path, m)) continue;
		std::string p = path;
		bool in = p.find ("Edit/") != std::string::npos || p.find ("Tools/") != std::string::npos || p.find ("PNG") != std::string::npos || p.find ("Save") != std::string::npos;
		if (in) menu->mode (i, open ? menu->mode (i) & ~FL_MENU_INACTIVE : menu->mode (i) | FL_MENU_INACTIVE);
	}
	win->redraw ();
}

static void title () {
	whatToShow ();
	std::string t = NAME;
	if (editor->isOpen ()) t = std::string (editor->dirty () ? "* " : "") + fl_filename_name (editor->folder ().c_str ()) + " - " + NAME;
	win->copy_label (t.c_str ());
}

static bool save () {
	std::string err;
	if (editor->conflict () && fl_choice ("The files have also changed outside.\nWrite yours over them?", "Cancel", "Write mine", nullptr) != 1) return false;
	if (editor->save (err)) { status->copy_label ("Saved"); return true; }
	fl_alert ("It can't be saved.\n%s", err.c_str ());
	return false;
}

// Can what is open be left? It asks if there are changes
static bool leave () {
	if (!editor->dirty ()) return true;
	switch (fl_choice ("There are changes.", "Cancel", "Save", "Don't save")) {
		case 1: return save ();
		case 2: return true;
	}
	return false;
}

static bool openFolder (std::string f, bool quiet = false) {
	char abs [FL_PATH_MAX];
	fl_filename_absolute (abs, sizeof abs, f.c_str ());
	f = abs;
	for (char &c : f) if (c == '\\') c = '/';
	while (f.size () > 1 && f.back () == '/') f.pop_back ();

	std::string err;
	if (!editor->open (f, err)) {
		if (!quiet) fl_alert ("This is not the folder of a game.\n%s", err.c_str ());
		return false;
	}
	prefs.set ("folder", f.c_str ());
	prefs.flush ();
	return true;
}

static std::string choose (int type, const char *t, const char *filter = nullptr, const char *preset = nullptr) {
	Fl_Native_File_Chooser c (type);
	c.title (t);
	if (filter) c.filter (filter);
	if (preset) c.preset_file (preset);
	c.options (Fl_Native_File_Chooser::SAVEAS_CONFIRM | Fl_Native_File_Chooser::USE_FILTER_EXT);
	if (editor->isOpen ()) c.directory (editor->folder ().c_str ());
	return c.show () == 0 ? c.filename () : "";
}

// --- The menus ---------------------------------------------------------------

static void cbOpen (Fl_Widget *, void *) {
	if (!leave ()) return;
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_DIRECTORY, "The folder of a game: a copy of src, or one in games");
	if (!f.empty ()) openFolder (f);
}
static void cbNew (Fl_Widget *, void *) {
	if (!leave ()) return;
	if (skeleton.empty ()) {
		fl_alert ("A new game is a copy of the folder src of MK1_81, and I can't find it.\n\nPut churrera81 in the folder of MK1_81, next to src.");
		return;
	}
	const char *n = fl_input ("Name of the game. A folder with this name will be made.\nLetters, numbers, - and _", "mygame");
	if (!n || !*n) return;
	std::string name = n;
	for (unsigned char c : name) if (!isalnum (c) && c != '-' && c != '_') { fl_alert ("Only letters without accents, numbers, - and _"); return; }
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_DIRECTORY, ("Where to put " + name).c_str ()), err;
	if (f.empty ()) return;
	f += "/" + name;
	if (!newGame (skeleton, f, err)) { fl_alert ("%s", err.c_str ()); return; }
	openFolder (f);
}
static void cbSample (Fl_Widget *w, void *) { openFolder (samples + "/" + w->label ()); }
static void cbSave (Fl_Widget *, void *) { if (editor->dirty ()) save (); }
static void cbQuit (Fl_Widget *, void *) { if (leave ()) win->hide (); }

static void cbExport (Fl_Widget *, void *) {
	if (!editor->isOpen ()) return;
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_SAVE_FILE, "Export to PNG", "PNG\t*.png", editor->sheet () ? "sprites.png" : "tiles.png"), err;
	if (!f.empty () && !editor->exportPng (f, err)) fl_alert ("%s:\n%s", f.c_str (), err.c_str ());
}

static void cbImport (Fl_Widget *, void *) {
	if (!editor->isOpen ()) return;
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_FILE, "Import from PNG", "PNG\t*.png"), err;
	if (!f.empty () && !editor->importPng (f, err)) fl_alert ("%s:\n%s", f.c_str (), err.c_str ());
}

static void cbOp (Fl_Widget *, void *p) { editor->apply ((GfxEditor::Op) (fl_intptr_t) p); }
static void cbColour (Fl_Widget *, void *p) { editor->colour ((int) (fl_intptr_t) p); }
static void cbAbout (Fl_Widget *, void *) {
	fl_message_title (NAME);
	fl_message ("%s\n\nThe companion application of MTE MK1_81,\nthe engine for ZX81 games.\n\nCopyleft 2026 The Mojon Twins. LGPLv3", NAME);
}

static void makeMenu () {
	auto add = [] (const char *l, int key, Fl_Callback *cb, fl_intptr_t p = 0, int flags = 0) { menu->add (l, key, cb, (void *) p, flags); };
	add ("&File/&New game...", FL_CTRL + 'n', cbNew);
	add ("&File/&Open...", FL_CTRL + 'o', cbOpen);
	add ("&File/&Save", FL_CTRL + 's', cbSave, 0, FL_MENU_DIVIDER);
	add ("&File/&Import from PNG...", 0, cbImport);
	add ("&File/&Export to PNG...", FL_CTRL + 'e', cbExport, 0, FL_MENU_DIVIDER);
	add ("&File/&Quit", FL_CTRL + 'q', cbQuit);
	add ("&Edit/&Undo", FL_CTRL + 'z', [] (Fl_Widget *, void *) { editor->undo (); });
	add ("&Edit/&Redo", FL_CTRL + 'y', [] (Fl_Widget *, void *) { editor->redo (); }, 0, FL_MENU_DIVIDER);
	add ("&Edit/&Copy", FL_CTRL + 'c', [] (Fl_Widget *, void *) { editor->copy (); });
	add ("&Edit/&Paste", FL_CTRL + 'v', [] (Fl_Widget *, void *) { editor->paste (); }, 0, FL_MENU_DIVIDER);
	add ("&Edit/Flip left and right", 'h', cbOp, GfxEditor::FLIP_H);
	add ("&Edit/Flip up and down", 'v', cbOp, GfxEditor::FLIP_V);
	add ("&Edit/Invert", 'i', cbOp, GfxEditor::INVERT);
	add ("&Edit/Move left", FL_CTRL + FL_Left, cbOp, GfxEditor::LEFT);
	add ("&Edit/Move right", FL_CTRL + FL_Right, cbOp, GfxEditor::RIGHT);
	add ("&Edit/Move up", FL_CTRL + FL_Up, cbOp, GfxEditor::UP);
	add ("&Edit/Move down", FL_CTRL + FL_Down, cbOp, GfxEditor::DOWN);
	add ("&Edit/Clear", FL_Delete, cbOp, GfxEditor::CLEAR);
	add ("&Tools/Tiles", 't', [] (Fl_Widget *, void *) { editor->sheet (GfxEditor::TILES); });
	add ("&Tools/Sprites", 's', [] (Fl_Widget *, void *) { editor->sheet (GfxEditor::SPRITES); }, 0, FL_MENU_DIVIDER);
	add ("&Tools/Characters", 'c', [] (Fl_Widget *, void *) { editor->tool (GfxEditor::CHARACTERS); });
	add ("&Tools/Paint", 'p', [] (Fl_Widget *, void *) { editor->tool (GfxEditor::PAINT); });
	add ("&Tools/Paint black", 'b', cbColour, BLACK);
	add ("&Tools/Paint white", 'w', cbColour, WHITE);
	add ("&Tools/Paint grey", 'g', cbColour, GREY);
	add ("&Help/&About...", 0, cbAbout);
}

static void makeWelcome (int x, int y, int w, int h) {
	welcome = new Fl_Group (x, y, w, h);
	int bw = 320, bx = x + (w - bw) / 2, by = y + 60;
	Fl_Box *b = new Fl_Box (x, by, w, 40, NAME);
	b->labelfont (FL_HELVETICA_BOLD);
	b->labelsize (28);
	b = new Fl_Box (x, by + 42, w, 24, "Tiles and sprites belong to a game. Make a new one, or open one you have.");
	b->labelsize (14);
	by += 90;
	if (skeleton.empty ()) {
		b = new Fl_Box (x, by - 24, w, 20, "To make new ones, this program has to be in the folder of MK1_81, next to src.");
		b->labelcolor (fl_rgb_color (170, 0, 0));
		by += 14;
	}
	Fl_Button *k = new Fl_Button (bx, by, bw, 36, "New game...");
	k->callback (cbNew);
	k = new Fl_Button (bx, by + 44, bw, 36, "Open a game...");
	k->callback (cbOpen);
	by += 100;

	// The sample games, if they are here
	std::vector<std::string> v;
	for (auto &s : subfolders (samples)) if (v.size () < 6 && fileExists (samples + "/" + s + "/gfx/tiles.txt")) v.push_back (s);
	if (!v.empty ()) {
		new Fl_Box (x, by, w, 24, "Or see how these are made:");
		int cols = std::min (3, (int) v.size ()), sw = 100, sx = x + (w - cols * (sw + 10) + 10) / 2;
		for (size_t i = 0; i < v.size (); i ++) {
			k = new Fl_Button (sx + (int) i % 3 * (sw + 10), by + 30 + (int) i / 3 * 38, sw, 30);
			k->copy_label (v [i].c_str ());
			k->callback (cbSample);
		}
	}
	Fl_Box *rest = new Fl_Box (x, y + h - 20, w, 20);
	welcome->resizable (rest);
	welcome->end ();
}

static int events (int e, Fl_Window *w) {
	int r = Fl::handle_ (e, w);
	// Back from another program
	if (e == FL_FOCUS && w == win && !Fl::modal ()) editor->checkOutside ();
	return r;
}

static int commandLine (char **argv) {
	std::string err, what = argv [3], op = argv [2];
	bool ok = editor->open (argv [1], err);
	editor->sheet (what == "sprites" ? GfxEditor::SPRITES : GfxEditor::TILES);
	if (ok && op == "--export-png") ok = editor->exportPng (argv [4], err);
	else if (ok && op == "--import-png") ok = editor->importPng (argv [4], err) && editor->save (err);
	else if (ok) { ok = false; err = "unknown option " + op; }
	if (!ok) fprintf (stderr, "churrera81: %s\n", err.c_str ());
	return ok ? 0 : 1;
}

int main (int argc, char **argv) {
	Fl::args_to_utf8 (argc, argv);			// On Windows they come in another code
	Fl::scheme ("gtk+");
	Fl::get_system_colors ();
	Fl::background (214, 214, 214);
	Fl::background2 (255, 255, 255);
	Fl::foreground (0, 0, 0);
	Fl::visual (FL_DOUBLE | FL_RGB);
	fl_message_title_default (NAME);

	// The folders of MK1_81, if the program is there
	std::string here = programFolder ();
	if (fileExists (here + "/src/gfx/tiles.txt") && fileExists (here + "/src/dev/engine.h")) skeleton = here + "/src";
	samples = here + "/games";

	win = new Fl_Double_Window (1260, 720, NAME);
	menu = new Fl_Menu_Bar (0, 0, 1260, 26);
	menu->box (FL_FLAT_BOX);
	menu->menu_box (FL_BORDER_BOX);			// Or they would be flat too
	editor = new GfxEditor (0, 26, 1260, 670);
	makeWelcome (0, 26, 1260, 670);
	editor->hide ();
	status = new Fl_Box (0, 696, 1260, 24);
	status->box (FL_FLAT_BOX);
	status->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	status->labelsize (12);
	win->end ();
	win->resizable (editor);
	win->size_range (1060, 520);

	// It has to fit in the screen, with its title and the bar of the system
	int sx, sy, sw, sh;
	Fl::screen_work_area (sx, sy, sw, sh);
	int ww = std::min (1260, sw - 16), wh = std::min (720, sh - 48);
	win->resize (sx + (sw - ww) / 2, sy + 32 + (sh - 40 - wh) / 2, ww, wh);
	win->callback (cbQuit);
	makeMenu ();
	editor->onChange = title;
	editor->onStatus = [] (const std::string &s) { status->copy_label (s.c_str ()); };

	if (argc == 5) return commandLine (argv);

	win->show (1, argv);
	Fl::event_dispatch (events);

	if (argc > 1) openFolder (argv [1]);
	else {
		char *f = nullptr;
		prefs.get ("folder", f, "");
		if (f && *f) openFolder (f, true);
		free (f);
	}
	title ();
	return Fl::run ();
}
