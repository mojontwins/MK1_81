// main.cpp - Churrera '81: the companion application of MTE MK1_81
// Copyleft 2026 The Mojon Twins
//
// On the left, the tree of the project. On the right, the page of what is
// chosen there: see gfxeditor.h and pages.h.
//
//   churrera81 [FOLDER OF THE GAME]
//
// And without a window, to use from other programs:
//
//   churrera81 FOLDER --export-png tiles|sprites FILE.png
//   churrera81 FOLDER --import-png tiles|sprites FILE.png

#include "codeeditor.h"
#include "files.h"
#include "gfxeditor.h"
#include "i18n.h"
#include "look.h"
#include "pages.h"
#include "process.h"
#include "pane.h"
#include "project.h"
#include "screeneditor.h"
#include "scripteditor.h"
#include "unzip.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/Fl_Preferences.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Spinner.H>
#include <FL/Fl_Tooltip.H>
#include <FL/Fl_Tree.H>
#include <FL/fl_ask.H>
#include <FL/filename.H>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
	#include <windows.h>
#endif

static const char *NAME = "Churrera '81";

static bool systemInSpanish ();
#ifdef _WIN32
	static const char *EXE = ".exe", *SYSTEM = "windows";
#else
	static const char *EXE = "", *SYSTEM = "linux";
#endif

static Fl_Double_Window *win;
static Fl_Menu_Bar *menu;
static Fl_Box *status;
static Fl_Group *all;					// All but the menu and the status
static Fl_Group *welcome;				// Instead of the project, until there is a game
static Fl_Group *project;
static Fl_Tree *tree;
static MemoryBar *smallBar;

static GfxEditor *editor;
static SettingsPage *settingsPage;
static BehavioursPage *behavioursPage;
static MapPage *mapPage;
static BuildPage *buildPage;
static ScreenEditor *screens;
static Fl_Group *codePage, *scriptPage;	// The editors are made in them when they are shown

static std::string home, skeleton, samples;	// MK1_81, and its folders src and games
static Fl_Preferences prefs (Fl_Preferences::USER_L, "mojontwins.com", "churrera81");

// The game
static Config config;
static Map map;
static std::string mapError;
static std::vector<int> mapBehaviours;	// The ones the project of Aportador had
static Child aportador;
static bool aportadorOpen;
static Process builder;
static Process solver;
static bool runAfter, solveAfter;

// What there is in the tree
struct Node {
	enum Kind { NONE, SETTINGS, TILES, SPRITES, BEHAVIOURS, MAP, TITLE, ENDING, SCRIPT, CODE, BUILD } kind;
	int n = 0;							// Page of the settings
	std::string file;					// Of CODE, from dev
	Fl_Tree_Item *item = nullptr;
};
static std::vector<Node> nodes;
static Node::Kind shown = Node::NONE;
static int shownPage;

static void say (const std::string &s) { status->copy_label (s.c_str ()); }

static std::string pref (const char *name) {
	char *v = nullptr;
	prefs.get (name, v, "");
	std::string s = v ? v : "";
	free (v);
	return s;
}
static void setPref (const char *name, const std::string &v) { prefs.set (name, v.c_str ()); prefs.flush (); }

static std::string slashes (std::string s) {
	#ifdef _WIN32
		for (char &c : s) if (c == '\\') c = '/';
	#endif
	while (s.size () > 1 && s.back () == '/' && s [s.size () - 2] != ':') s.pop_back ();
	return s;
}

// --- What is shown ---------------------------------------------------------------

static bool isDirty () { return editor->isOpen () && (editor->dirty () || config.dirty () || screens->dirty () || scriptDirty () || codeDirty ()); }

static void title () {
	std::string t = NAME;
	if (editor->isOpen ()) t = std::string (isDirty () ? "* " : "") + fl_filename_name (editor->folder ().c_str ()) + " - " + NAME;
	if (!win->label () || t != win->label ()) win->copy_label (t.c_str ());
}

// The menu, in English, by what FLTK calls each entry
static std::map<std::string, std::string> menuNames;

// Without a game there is only the welcome. Edit and Tools are for what is drawn
static void menuState () {
	bool open = editor->isOpen (), gfx = open && (shown == Node::TILES || shown == Node::SPRITES), scr = open && (shown == Node::TITLE || shown == Node::ENDING);
	for (int i = 0; i < menu->size (); i ++) {
		char path [300] = "";
		const Fl_Menu_Item *m = menu->menu () + i;
		if (!m->text || m->submenu () || menu->item_pathname (path, sizeof path, m)) continue;
		std::string p = menuNames [path];
		auto has = [&] (const char *s) { return p.find (s) != std::string::npos; };
		bool on = has ("Edit/") || has ("Tools/") || has ("PNG") ? gfx || scr : has ("Save") || has ("Game/") ? open : true;
		menu->mode (i, on ? menu->mode (i) & ~FL_MENU_INACTIVE : menu->mode (i) | FL_MENU_INACTIVE);
	}
	if (open) { welcome->hide (); project->show (); } else { project->hide (); welcome->show (); }
	win->redraw ();
}

static void refreshMemory () { smallBar->memory = buildPage->bar->memory = memory (editor->folder (), config); smallBar->redraw (); buildPage->bar->redraw (); }

// Puts in the page what may have changed
static void fillPage () {
	if (shown == Node::SETTINGS) settingsPage->set (&config, shownPage, map.isApor && aportadorOpen);
	if (shown == Node::BEHAVIOURS) behavioursPage->set (&config, editor->cells (GfxEditor::TILES));
	if (shown == Node::MAP) mapPage->set (&map, &config, editor->cells (GfxEditor::TILES), mapError, aportadorOpen);
}

// What the script editor shows of the game, as it is now
static ScriptContext scriptContext () {
	ScriptContext c;
	c.scriptFile = editor->folder () + "/script/script.spt";
	c.relName = "script.spt";
	c.toolsDir = skeleton.empty () ? editor->folder () + "/utils" : skeleton + "/utils";
	#ifndef _WIN32
		if (!fileExists (c.toolsDir + "/msc4")) c.toolsDir = editor->folder () + "/utils";
	#endif
	c.dark = darkTheme ();
	c.font = codeFont.regular; c.fontBold = codeFont.bold; c.fontItalic = codeFont.italic; c.fontSize = codeFont.size;
	c.maxFlags = config.number ("MAX_FLAGS", 32);
	c.behaviours = {{1, tr ("kills")}, {2, tr ("hides")}, {4, tr ("platform")}, {8, tr ("solid")}, {64, tr ("pick-up")}, {128, "SPECIAL TILE"}};
	c.onDirtyChange = title;
	ScriptMap &m = c.map;
	for (auto &t : editor->cells (GfxEditor::TILES)) {
		std::vector<unsigned char> p (1024);
		for (int i = 0; i < 1024; i ++) p [i] = charPixel (t [i / 256 * 4 + i % 32 / 8], i % 8, i / 32 % 8);
		m.pixels.push_back (p);
	}
	m.behs = config.behaviours;
	if (!mapError.empty ()) return c;
	m.mapW = map.w; m.mapH = map.h; m.scrW = map.roomW; m.scrH = map.roomH;
	for (int y = 0; y < map.h * map.roomH; y ++) for (int x = 0; x < map.w * m.scrW; x ++) m.tiles.push_back (map.tile (x, y));
	for (int n = 0; n < map.w * map.h; n ++) {
		Map::Hotspot h = map.hotspot (n);
		m.hotspots.push_back ({h.x, h.y, h.type});
		m.enemies.push_back ({});
		for (auto &e : map.enemies (n)) m.enemies.back ().push_back ({e.type, e.x1, e.y1, e.speed > 0 ? e.x2 : e.x1, e.speed > 0 ? e.y2 : e.y1});
	}
	return c;
}

static void selectNode (const Node &n);
static void findResults (const std::string &t);

static CodeContext codeContext () {
	CodeContext c;
	c.devDir = editor->folder () + "/dev";
	c.configText = [] { std::string o; for (char k : config.text ()) if (k != '\r') o += k; return o; };
	c.dark = darkTheme ();
	c.font = codeFont.regular; c.fontBold = codeFont.bold; c.fontItalic = codeFont.italic; c.fontSize = codeFont.size;
	c.autoIndent = pref ("code_autoindent") != "0";
	c.functionList = pref ("code_functions") == "1";
	c.onOptions = [] (bool indent, bool functions) {
		bool was = pref ("code_functions") == "1";
		setPref ("code_autoindent", indent ? "1" : "0");
		setPref ("code_functions", functions ? "1" : "0");
		// The page again, but not from inside of its button
		if (functions != was) Fl::add_timeout (0, [] (void *) {
			if (shown != Node::CODE) return;
			codePageClosed ();
			codePage->clear ();
			codePage->begin ();
			codePageCreate (codeContext (), codePage->x () + 10, codePage->y () + 6, codePage->w () - 18, codePage->h () - 10);
			codePage->end ();
			codePage->redraw ();
		});
	};
	c.onDirtyChange = title;
	c.onFileShown = [] (const std::string &rel) { for (auto &n : nodes) if (n.kind == Node::CODE && n.file == rel) { Node k = n; selectNode (k); return; } };
	c.origDir = skeleton.empty () ? "" : skeleton + "/dev";
	c.gameName = fl_filename_name (editor->folder ().c_str ());
	c.onLog = findResults;
	return c;
}

// The editors go with their page. What is not saved stays
static void leaveEditors () {
	if (shown == Node::CODE) { codePageClosed (); codePage->clear (); }
	if (shown == Node::SCRIPT) { scriptPageClosed (); scriptPage->clear (); }
}

static void selectNode (const Node &n) {
	Fl_Tree_Item *i = n.item;
	if (!i || i->is_selected ()) return;
	tree->select_only (i, 0);
	for (Fl_Tree_Item *p = i->parent (); p; p = p->parent ()) p->open ();
	tree->redraw ();
}

static void show (const Node &n) {
	if (n.kind == Node::NONE) return;
	bool same = shown == n.kind;
	if (n.kind == Node::CODE && same) { codeOpen (n.file); return; }
	leaveEditors ();
	shown = n.kind;
	shownPage = n.n;
	Fl_Group *page = nullptr;
	switch (n.kind) {
		case Node::TILES: case Node::SPRITES: editor->sheet (n.kind == Node::SPRITES ? GfxEditor::SPRITES : GfxEditor::TILES); page = editor; break;
		case Node::SETTINGS: page = settingsPage; break;
		case Node::BEHAVIOURS: page = behavioursPage; break;
		case Node::MAP: page = mapPage; break;
		case Node::TITLE: case Node::ENDING: screens->screen (n.kind == Node::ENDING ? ScreenEditor::ENDING : ScreenEditor::TITLE); page = screens; break;
		case Node::SCRIPT:
			page = scriptPage;
			page->begin ();
			scriptPageCreate (scriptContext (), page->x () + 10, page->y () + 6, page->w () - 18, page->h () - 10);
			page->end ();
			break;
		case Node::CODE:
			page = codePage;
			page->begin ();
			codePageCreate (codeContext (), page->x () + 10, page->y () + 6, page->w () - 18, page->h () - 10);
			page->end ();
			codeOpen (n.file);
			break;
		default: page = buildPage;
	}
	for (Fl_Group *g : {(Fl_Group *) editor, (Fl_Group *) settingsPage, (Fl_Group *) behavioursPage, (Fl_Group *) mapPage, (Fl_Group *) buildPage, (Fl_Group *) screens, codePage, scriptPage})
		if (g == page) g->show (); else g->hide ();
	fillPage ();
	selectNode (n);
	menuState ();
	say ("");
}

// Lines of the build and of the searches: the place they are about
static bool lineOfLog (const std::string &l, bool go) {
	CodeError e;
	if (codeParseError (l, e)) {
		for (auto &n : nodes) if (n.kind == Node::CODE && n.file == e.file) {
			if (go) { Node k = n; show (k); codeOpen (e.file, e.line); }
			return true;
		}
		return false;
	}
	if (l.find ("mapa.apor") != std::string::npos) { if (go) for (auto &n : nodes) if (n.kind == Node::MAP) { Node k = n; show (k); return true; } return !go; }
	if (l.find ("*** ERROR") == std::string::npos) return false;
	size_t p = l.find ("line ");
	if (p == std::string::npos && (p = l.find ("@ ")) != std::string::npos) p -= 3;
	for (auto &n : nodes) if (n.kind == Node::SCRIPT) {
		if (go) { Node k = n; show (k); if (p != std::string::npos) scriptGoto (atoi (l.c_str () + p + 5)); }
		return true;
	}
	return false;
}

static void show (Node::Kind k) { for (auto &n : nodes) if (n.kind == k) { Node c = n; show (c); return; } }

static void makeTree () {
	nodes.clear ();
	tree->clear_children (tree->root ());
	tree->root_label (fl_filename_name (editor->folder ().c_str ()));
	auto add = [] (const std::string &group, const std::string &name, Node::Kind k, int n = 0, const std::string &file = "") {
		std::string p = trPath (group);
		if (!p.empty ()) p += "/";
		for (char c : tr (name)) { if (c == '/' || c == '\\') p += '\\'; p += c; }
		Node o;
		o.kind = k; o.n = n; o.file = file; 
		o.item = tree->add (p.c_str ());
		if (o.item) nodes.push_back (o);
	};
	const std::string &f = editor->folder ();
	add ("Graphics", "Tiles", Node::TILES);
	add ("Graphics", "Sprites", Node::SPRITES);
	add ("Graphics", "Tile behaviours", Node::BEHAVIOURS);
	add ("", "Map and enemies", Node::MAP);
	for (size_t i = 0; i < config.pages.size (); i ++) {
		const auto &p = config.pages [i];
		add (p.section.empty () ? "Configuration" : "Configuration/" + p.section, p.title, Node::SETTINGS, (int) i);
	}
	add ("Screens", "Title", Node::TITLE);
	add ("Screens", "Ending", Node::ENDING);
	if (fileExists (f + "/script/script.spt")) add ("", "Script", Node::SCRIPT);
	std::vector<std::string> engine;
	for (auto &n : codeFiles (f + "/dev")) {
		if (n.compare (0, 6, "custom") == 0 || n == "screens.h") add ("Code", n, Node::CODE, 0, n);
		else engine.push_back (n);
	}
	for (auto &n : engine) {
		size_t p = n.rfind ('/');
		add (p == std::string::npos ? "Code/Engine" : "Code/Engine/" + n.substr (0, p), p == std::string::npos ? n : n.substr (p + 1), Node::CODE, 0, n);
		if (codeReadOnly (n) && nodes.back ().item) nodes.back ().item->labelfgcolor (fl_rgb_color (120, 120, 120));
	}
	add ("", "Build and memory", Node::BUILD);
	for (const char *g : {"Configuration", "Code/Engine", "Code/Engine/system"}) tree->close (trPath (g).c_str (), 0);
	tree->redraw ();
}

// --- The map, in step with the rest ------------------------------------------------

// The tiles, the behaviours and the size, to the project of Aportador
static bool pushToMap (std::string &err) {
	if (!map.isApor || aportadorOpen) return true;		// It would write over it. When it is closed
	std::string png, tmp = editor->folder () + "/map/tiles.new.png";
	if (!editor->exportPng (GfxEditor::TILES, tmp, err)) { err = tmp + ": " + err; return false; }
	readFile (tmp, png);
	removeFile (tmp);
	map.setTileset (png);
	map.setBehaviours (config.behaviours);
	map.resize (config.number ("MAP_W", map.w), config.number ("MAP_H", map.h), config.number ("ROOM_H", map.roomH), config.number ("ROOM_W", 8));
	mapBehaviours = config.behaviours;
	return map.save (err);
}

// Rooms are numbered by rows: with another width, the first and the last one
// have another number. Returns what changes
static std::string renumber (int from, int to, bool now) {
	std::string what;
	if (from != to && from > 0) for (const char *k : {"SCR_INICIO", "SCR_FIN"}) {
		int n = config.number (k, -1), m = n / from * to + n % from;
		if (n < 0 || n == m || n % from >= to) continue;
		what += std::string (what.empty () ? "" : ", ") + k + " from " + std::to_string (n) + " to " + std::to_string (m);
		if (now) config.setNumber (k, m);
	}
	return what;
}

// The size and the behaviours, from the project of Aportador
static void sizeToConfig () {
	if (!map.isApor || !mapError.empty ()) return;
	std::string rooms = renumber (config.number ("MAP_W", map.w), map.w, true);
	bool any = config.setNumber ("MAP_W", map.w);
	any |= config.setNumber ("MAP_H", map.h);
	any |= config.setNumber ("ROOM_H", map.roomH);
	if (config.number ("ROOM_W", 8) != map.roomW) { config.setRoomW (map.roomW); any = true; }
	if (config.number ("ROOM_W", 8) != map.roomW) mapError = tr ("The rooms are wide, and config.h is from before them. Copy the line of ROOM_W from the config.h in src");
	if (any) say (tr ("The size of the map has changed in Aportador, and the configuration too") + (rooms.empty () ? "" : ". " + rooms));

}

static void loadMap () {
	mapError.clear ();
	map.load (editor->folder (), config, mapError);
}

static void pullFromMap () {
	if (!map.changedOutside ()) return;
	bool dirty = config.dirty ();
	std::string err;
	loadMap ();
	sizeToConfig ();
	if (mapError.empty ()) {
		std::vector<int> b = map.behaviours ();
		for (size_t i = 0; i < b.size () && i < mapBehaviours.size (); i ++) if (b [i] != mapBehaviours [i]) config.setBehaviour ((int) i, b [i]);
		if (!b.empty ()) mapBehaviours = b;
	}
	// So that comp.bat finds it all right too
	if (!dirty && !config.save (err)) fl_alert ("%s: %s", config.path ().c_str (), err.c_str ());
	editor->checkOutside ();
	fillPage ();
	title ();
}

static void watch (void *) {
	if (aportadorOpen) {
		bool open = aportador.running ();
		pullFromMap ();
		if (!open) {
			std::string err;
			aportadorOpen = false;
			if (!isDirty () && !pushToMap (err)) fl_alert ("%s", err.c_str ());
			fillPage ();
		}
	}
	Fl::repeat_timeout (0.7, watch);
}

// From the .txt files to a project
static bool convertMap (bool keepOld) {
	const std::string f = editor->folder ();
	std::string err;
	map.setBehaviours (config.behaviours);
	if (!map.save (err) || !pushToMap (err)) { fl_alert ("%s", err.c_str ()); return false; }
	for (const char *n : {"/map/mapa.txt", "/enems/enems.txt"})
		if (!keepOld) removeFile (f + n);
		else if (!toOld (f + n, err)) { fl_alert ("%s", err.c_str ()); return false; }
	return true;
}

static bool freshBuild () {
	if (!oldBuild (editor->folder ())) return true;
	if (skeleton.empty ()) { fl_alert (tr ("comp.bat and utils of this game are from before Aportador projects.\nTo bring the new ones, churrera81 has to be in the folder of MK1_81, next to src.")); return false; }
	if (fl_choice (tr ("comp.bat, comp.sh and utils of this game are from before Aportador projects.\nBring the new ones from src? Your comp.bat and comp.sh stay as .old"), tr ("Cancel"), tr ("Bring them"), nullptr) != 1) return false;
	std::string err;
	if (updateBuild (skeleton, editor->folder (), err)) return true;
	fl_alert ("%s", err.c_str ());
	return false;
}

// --- Save, open ------------------------------------------------------------------

static bool save () {
	std::string err;
	bool outside = editor->conflict () || screens->conflict () || (config.dirty () && config.changedOutside ());
	if (outside && fl_choice (tr ("Some files have also changed outside.\nWrite yours over them?"), tr ("Cancel"), tr ("Write mine"), nullptr) != 1) return false;
	if (map.isApor && !aportadorOpen && map.wouldLose (config.number ("MAP_W"), config.number ("MAP_H"), config.number ("ROOM_H"), goodRoomW (config.number ("ROOM_W", 8)) ? config.number ("ROOM_W", 8) : map.roomW)
		&& fl_choice (tr ("The map is going to be smaller, and there are tiles in what is left out.\nThey will be lost."), tr ("Cancel"), tr ("Make it smaller"), nullptr) != 1) return false;
	if (map.isApor && !aportadorOpen) {
		std::string rooms = renumber (map.w, config.number ("MAP_W"), false);
		if (!rooms.empty ()) {
			std::string q = tr ("The map has another width, so its rooms have other numbers. To be the same rooms:\n") + rooms;
			if (config.isOn ("ACTIVATE_SCRIPTING")) q += tr ("\n\nLook at the rooms in the script too.");
			int c = fl_choice ("%s", tr ("Cancel"), tr ("Change them"), tr ("Leave them"), q.c_str ());
			if (!c) return false;
			if (c == 1) renumber (map.w, config.number ("MAP_W"), true);
		}
	}
	if (!editor->save (err) || !config.save (err) || !screens->save (err) || !scriptSave (err) || !codeSave (err)) { fl_alert (tr ("Not everything could be saved.\n%s"), err.c_str ()); return false; }
	editor->checkOutside ();			// The names of the tiles depend on the settings
	if (!pushToMap (err)) { fl_alert ("%s", err.c_str ()); return false; }
	if (!map.isApor) loadMap ();
	fillPage ();
	title ();
	say (tr ("Saved"));
	return true;
}

// Can what is open be left? It asks if there are changes
static bool leave () {
	if (builder.running () || solver.running ()) { fl_alert ("%s", tr ("The game is being built or checked. Wait, or stop it.")); return false; }
	if (!isDirty ()) return true;
	switch (fl_choice (tr ("There are changes."), tr ("Cancel"), tr ("Save"), tr ("Don't save"))) {
		case 1: return save ();
		case 2: return true;
	}
	return false;
}

static bool openFolder (std::string f, bool quiet = false) {
	char abs [FL_PATH_MAX];
	fl_filename_absolute (abs, sizeof abs, f.c_str ());
	f = slashes (abs);

	std::string err;
	Config c;
	if (!c.load (f + "/dev/config.h", err) || !editor->open (f, err)) {
		if (!quiet) fl_alert (tr ("This is not the folder of a game.\n%s"), err.c_str ());
		return false;
	}
	leaveEditors ();
	shown = Node::NONE;
	config = c;
	scriptForget ();
	codeForget ();
	scriptPreload (scriptContext ().toolsDir);
	screens->open (f);
	aportadorOpen = false;
	loadMap ();
	mapBehaviours = config.behaviours;
	if (map.isApor && newer (f + "/map/mapa.apor", f + "/dev/config.h")) {
		std::vector<int> b = map.behaviours ();
		for (size_t i = 0; i < b.size (); i ++) config.setBehaviour ((int) i, b [i]);
	}
	buildPage->clear ();
	makeTree ();
	show (Node::TILES);
	sizeToConfig ();
	refreshMemory ();
	title ();
	setPref ("folder", f);
	return true;
}

// Back from another program
static void checkOutside () {
	if (!editor->isOpen ()) return;
	std::string err;
	if (!config.dirty () && config.changedOutside ()) {
		size_t pages = config.pages.size ();
		Config c;
		if (c.load (config.path (), err)) {
			config = c;
			if (config.pages.size () != pages) { makeTree (); show (Node::TILES); }
		}
	}
	editor->checkOutside ();
	screens->checkOutside ();
	if (map.isApor || map.changedOutside ()) pullFromMap ();
	else loadMap ();
	if (shown == Node::MAP || shown == Node::BEHAVIOURS) fillPage ();
	title ();
}

static std::string choose (int type, const char *t, const char *filter = nullptr, const char *preset = nullptr, const std::string &dir = "") {
	Fl_Native_File_Chooser c (type);
	c.title (t);
	if (filter) c.filter (filter);
	if (preset) c.preset_file (preset);
	c.options (Fl_Native_File_Chooser::SAVEAS_CONFIRM | Fl_Native_File_Chooser::USE_FILTER_EXT);
	if (!dir.empty ()) c.directory (dir.c_str ());
	else if (editor->isOpen ()) c.directory (editor->folder ().c_str ());
	return c.show () == 0 ? slashes (c.filename ()) : "";
}

// --- Programs --------------------------------------------------------------------

static bool isZ88dk (const std::string &f) { return !f.empty () && fileExists (f + "/bin/zcc" + EXE); }

static std::string findZ88dk () {
	const char *e = fl_getenv ("Z88DK");
	for (const std::string &f : {pref ("z88dk"), slashes (e ? e : ""), std::string ("C:/z88dk10-orig"), home + "/env/z88dk"}) if (isZ88dk (f) && f.find (' ') == std::string::npos) return f;
	return "";
}

static std::string chooseZ88dk () {
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_DIRECTORY, tr ("The folder of z88dk 1.10"));
	if (f.empty ()) return "";
	if (!isZ88dk (f)) { fl_alert (tr ("There is no bin/zcc%s in\n%s"), EXE, f.c_str ()); return ""; }
	if (f.find (' ') != std::string::npos) { fl_alert (tr ("This z88dk does not work in a folder with spaces in its name.")); return ""; }
	return f;
}

#ifdef _WIN32
static bool installZ88dk () {
	std::string err, to = "C:/z88dk10-orig";
	fl_cursor (FL_CURSOR_WAIT);
	Fl::check ();
	bool ok = unzip (home + "/env/z88dk10-orig.zip", to, err);
	fl_cursor (FL_CURSOR_DEFAULT);
	if (!ok) fl_alert (tr ("z88dk could not be installed.\n%s"), err.c_str ());
	return ok;
}
#endif

static std::string needZ88dk () {
	std::string f = findZ88dk ();
	if (!f.empty ()) return f;
	#ifdef _WIN32
		if (fileExists (home + "/env/z88dk10-orig.zip")) {
			int c = fl_choice (tr ("The compiler, z88dk 1.10, is needed.\nIt comes with MK1_81. Install it in C:\\z88dk10-orig?"), tr ("Cancel"), tr ("Install it"), tr ("I have it..."));
			if (c == 1 && installZ88dk ()) return findZ88dk ();
			if (c != 2) return "";
		}
	#else
		if (fl_choice (tr ("The compiler, z88dk 1.10, is needed.\ntools/linux/make_z88dk.sh makes it from its source."), tr ("Cancel"), tr ("I have it..."), nullptr) != 1) return "";
	#endif
	f = chooseZ88dk ();
	if (!f.empty ()) setPref ("z88dk", f);
	return f;
}

static std::string chooseEmulator () {
	#ifdef _WIN32
		return choose (Fl_Native_File_Chooser::BROWSE_FILE, tr ("The emulator: EightyOne.exe"), tr ("Programs\t*.exe"), nullptr, "C:/");
	#else
		return choose (Fl_Native_File_Chooser::BROWSE_FILE, tr ("The emulator"), nullptr, nullptr, "/usr/bin");
	#endif
}

static void runGame () {
	std::string p = editor->folder () + "/game.p", err;
	if (!fileExists (p)) { fl_alert (tr ("The game has not been built yet.")); return; }
	std::string e = pref ("emulator");
	if (e.empty () || !fileExists (e)) {
		if (fl_choice (tr ("Which emulator opens the games? EightyOne, for example, set to a ZX81 with 16K.\nYou can change it later in File > Settings."), tr ("Cancel"), tr ("Choose it..."), nullptr) != 1) return;
		e = chooseEmulator ();
		if (e.empty ()) return;
		setPref ("emulator", e);
	}
	#ifdef _WIN32
		for (char &c : p) if (c == '/') c = '\\';
	#endif
	static Child emulator;
	if (!emulator.start (e, {p}, e.substr (0, e.rfind ('/')), err)) fl_alert ("%s", err.c_str ());
}

// --- The settings of the application --------------------------------------------

static void rebuild (void *);

static void applyLook () {
	setTheme (pref ("theme") == "dark");
	setCodeFont (pref ("code_font"), atoi (pref ("code_size").c_str ()));
	std::string l = pref ("language");
	setLanguage (l.empty () ? systemInSpanish () : l == "es");
	fl_ok = tr ("OK"); fl_cancel = tr ("Cancel"); fl_close = tr ("Close"); fl_yes = tr ("Yes"); fl_no = tr ("No");
}

static void cbSettings (Fl_Widget *, void *) {
	Fl_Double_Window w (620, 486, tr ("Settings"));
	w.set_modal ();
	auto label = [] (int y, const char *t) {
		Fl_Box *b = new Fl_Box (20, y, 570, 24, t);
		b->labelfont (FL_HELVETICA_BOLD);
		b->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	};
	label (12, tr ("How it looks"));
	Fl_Choice theme (130, 42, 170, 26, tr ("Theme "));
	theme.add (tr ("Light"));
	theme.add (tr ("Dark"));
	theme.value (darkTheme ());
	Fl_Choice lang (420, 42, 170, 26, tr ("Language "));
	lang.add ("English");
	lang.add (tr ("Español"));
	lang.value (inSpanish ());

	auto list = systemFonts ();
	std::string now = pref ("code_font");
	Fl_Hold_Browser fonts (130, 80, 300, 130, tr ("Code font "));
	fonts.align (FL_ALIGN_LEFT_TOP);
	fonts.format_char (0);
	fonts.add (tr ("Courier (the usual one)"));
	fonts.value (1);
	for (size_t i = 0; i < list.size (); i ++) {
		fonts.add (list [i].first.c_str ());
		if (list [i].first == now) fonts.value ((int) i + 2);
	}
	fonts.middleline (fonts.value ());
	Fl_Spinner size (510, 80, 80, 26, tr ("Size "));
	size.range (6, 40);
	size.step (1);
	size.value (codeFont.size);
	Fl_Box tip (440, 112, 150, 98, tr ("For the code, the script and the build. Choose one with all its letters of the same width."));
	tip.align (FL_ALIGN_INSIDE | FL_ALIGN_TOP_LEFT | FL_ALIGN_WRAP);
	tip.labelsize (12);
	tip.labelcolor (dimColour ());
	Fl_Box sample (130, 218, 460, 64, "ENTERING SCREEN 3\n    IF PLAYER TOUCHES 7, 4   # 0O 1l");
	sample.box (FL_DOWN_BOX);
	sample.color (FL_BACKGROUND2_COLOR);
	sample.align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_CLIP);
	struct Look { Fl_Hold_Browser *f; Fl_Spinner *s; Fl_Box *b; std::vector<std::pair<std::string, Fl_Font>> *l; } look {&fonts, &size, &sample, &list};
	auto preview = [] (Fl_Widget *, void *p) {
		Look *k = (Look *) p;
		int v = k->f->value ();
		k->b->labelfont (v > 1 ? (*k->l) [v - 2].second : FL_COURIER);
		k->b->labelsize ((int) k->s->value ());
		k->b->redraw ();
	};
	fonts.callback (preview, &look);
	size.callback (preview, &look);
	preview (nullptr, &look);

	label (296, tr ("Programs"));
	Fl_Input z (130, 326, 350, 26, tr ("z88dk 1.10 ")), e (130, 360, 350, 26, tr ("Emulator "));
	Fl_Button zb (490, 326, 100, 26, tr ("Choose...")), eb (490, 360, 100, 26, tr ("Choose..."));
	Fl_Box t (130, 390, 460, 36, tr ("EightyOne, for example. It is started with the .p file of the game."));
	t.align (FL_ALIGN_INSIDE | FL_ALIGN_TOP_LEFT | FL_ALIGN_WRAP);
	t.labelsize (12);
	t.labelcolor (dimColour ());
	z.value (findZ88dk ().c_str ());
	e.value (pref ("emulator").c_str ());
	zb.callback ([] (Fl_Widget *, void *p) { std::string f = chooseZ88dk (); if (!f.empty ()) ((Fl_Input *) p)->value (f.c_str ()); }, &z);
	eb.callback ([] (Fl_Widget *, void *p) { std::string f = chooseEmulator (); if (!f.empty ()) ((Fl_Input *) p)->value (f.c_str ()); }, &e);

	Fl_Button cancel (380, 440, 100, 30, tr ("Cancel"));
	Fl_Return_Button ok (490, 440, 100, 30, tr ("OK"));
	static bool done;
	done = false;
	ok.callback ([] (Fl_Widget *b, void *) { done = true; b->window ()->hide (); });
	cancel.callback ([] (Fl_Widget *b, void *) { b->window ()->hide (); });
	w.end ();
	w.position (win->x () + (win->w () - w.w ()) / 2, win->y () + std::max (0, (win->h () - w.h ()) / 2));
	w.show ();
	while (w.shown ()) Fl::wait ();
	if (!done) return;

	std::string f = slashes (z.value ()), font = fonts.value () > 1 ? list [fonts.value () - 2].first : "";
	if (!f.empty () && !isZ88dk (f)) fl_alert (tr ("There is no bin/zcc%s in\n%s"), EXE, f.c_str ());
	else setPref ("z88dk", f);
	setPref ("emulator", slashes (e.value ()));
	if (theme.value () == (int) darkTheme () && lang.value () == (int) inSpanish () && font == now && (int) size.value () == codeFont.size) return;
	setPref ("theme", theme.value () ? "dark" : "light");
	setPref ("language", lang.value () ? "es" : "en");
	setPref ("code_font", font);
	setPref ("code_size", std::to_string ((int) size.value ()));
	// Everything is made again, but not from inside of the menu. If what is not
	// saved stops it, it will be seen the next time
	if (leave ()) Fl::add_timeout (0, rebuild);
}

static void build (bool run) {
	if (builder.running () || solver.running ()) return;
	if (!mapError.empty () && map.isApor) { fl_alert ("%s", mapError.c_str ()); return; }
	std::string z = needZ88dk (), err;
	if (z.empty () || !save () || (map.isApor && !freshBuild ())) return;
	const std::string &f = editor->folder ();
	show (Node::BUILD);
	buildPage->clear ();
	removeFile (f + "/game.p");			// If something fails, there is not an old one
	removeFile (f + "/dev/game.bin");
	runAfter = run;
	#ifdef _WIN32
		std::string bat = f + "/comp.bat";
		for (char &c : bat) if (c == '/') c = '\\';
		for (char &c : z) if (c == '/') c = '\\';
		std::vector<std::string> argv = {"cmd.exe", "/c", bat};
	#else
		std::vector<std::string> argv = {"/bin/sh", f + "/comp.sh"};
	#endif
	if (!builder.start (argv, f, {{"Z88DK", z}}, err)) { fl_alert ("%s", err.c_str ()); return; }
	buildPage->busy (true);
	say (tr ("Building..."));
}

static std::vector<CodeError> errorsOf (const std::string &t) {
	std::vector<CodeError> v;
	std::istringstream s (t);
	CodeError e;
	for (std::string l; std::getline (s, l);) if (codeParseError (l, e)) v.push_back (e);
	return v;
}

static void findResults (const std::string &t) {
	static std::string s;
	s = t;
	// Not from inside of the page that is left
	Fl::add_timeout (0, [] (void *) { show (Node::BUILD); buildPage->clear (); buildPage->add (s); buildPage->add (tr ("Click a line to go there\n")); });
}

static void solve ();

static void built (int code) {
	buildPage->busy (false);
	refreshMemory ();
	codeSetErrors (errorsOf (buildPage->text ()));
	if (code || !fileExists (editor->folder () + "/game.p")) {
		solveAfter = false;
		buildPage->add (tr ("\nIt was not built.\n"));
		say (buildPage->bar->memory.known && buildPage->bar->memory.free < 0 ? tr ("It does not fit in 16K") : tr ("It was not built. Click an error to go there"));
		return;
	}
	buildPage->add (tr ("\nReady: game.p\n"));
	say (tr ("Ready: game.p"));
	if (runAfter) runGame ();
	if (solveAfter) { solveAfter = false; solve (); }
}

// --- Can it be won? --------------------------------------------------------------

// The keys that may be needed, with the options of the game. See tools/emu/solve.c
static std::vector<std::string> solverKeys () {
	auto button = [] (const char *name) {
		for (auto &i : config.items) if (i.name == name && i.on) return std::string (i.value.find ("sp_FIRE") != std::string::npos ? "M" : i.value.find ("sp_UP") != std::string::npos ? "Q" : i.value.find ("sp_DOWN") != std::string::npos ? "A" : "");
		return std::string ();
	};
	std::vector<std::string> v = {"-", "O", "P"};
	auto add = [&] (const std::string &k) { if (!k.empty () && std::find (v.begin (), v.end (), k) == v.end ()) v.push_back (k); };
	if (config.isOn ("PLAYER_MOGGY_STYLE")) { add ("Q"); add ("A"); }
	else if ((config.isOn ("PLAYER_HAS_JUMP") && !config.isOn ("PLAYER_AUTOJUMP")) || config.isOn ("PLAYER_HAS_JETPAC")) {
		std::string j = button ("BUTTON_JUMP");
		if (!j.empty ()) { add (j); add ("O" + j); add ("P" + j); }
	}
	if (config.isOn ("PLAYER_CAN_FIRE")) add (button ("BUTTON_FIRE"));
	if (config.isOn ("ACTIVATE_SCRIPTING")) add (button ("BUTTON_SCRIPT"));
	return v;
}

static std::string solverLeft;			// The end of what it has written, without its line
static bool solverTold;

static std::string about (const char *format, const std::string &a, const std::string &b = "", const std::string &c = "", const std::string &d = "") {
	std::string o;
	for (const char *p = format; *p; p ++) {
		if (*p == '%' && p [1] >= '1' && p [1] <= '4') { p ++; o += *p == '1' ? a : *p == '2' ? b : *p == '3' ? c : d; }
		else o += *p;
	}
	return o;
}

// What it says, for people
static void solverSays (const std::string &t) {
	solverLeft += t;
	for (size_t e; (e = solverLeft.find ('\n')) != std::string::npos; solverLeft.erase (0, e + 1)) {
		std::string l = solverLeft.substr (0, e);
		int steps, room, objects, keys;
		auto seconds = [] (int steps) { return std::to_string (steps * std::max (1, config.number ("STEP_FRAMES", 3)) / 50); };
		size_t p = l.find ("Rooms within reach:");
		if (sscanf (l.c_str (), "%d steps, room %d, objects %d, keys %d", &steps, &room, &objects, &keys) == 4)
			buildPage->add (about (tr ("  Second %1: room %2, objects %3, keys %4\n"), seconds (steps), std::to_string (room), std::to_string (objects), std::to_string (keys)));
		else if (sscanf (l.c_str (), "Won in %d", &steps) == 1) {
			buildPage->add (about (tr ("\nYes, it can be won without losing a life, in about %1 seconds.\n"), seconds (steps)));
			solverTold = true;
		} else if (p != std::string::npos) {
			buildPage->add (about (tr ("\nNo way to win was found. From where it stopped, it can only reach rooms%1.\n"), l.substr (p + 19)));
			if (l.find ("too many") != std::string::npos) buildPage->add (tr ("The game is too big to look at everything, so there may be a way.\n"));
			buildPage->add (tr ("It only follows one path and it never goes back, so a player may still find a way.\nBut look at those rooms: something may be closing the way.\n"));
			solverTold = true;
		} else if (l.compare (0, 6, "solve:") == 0) { buildPage->add (l + "\n"); solverTold = true; }
	}
}

static void solve () {
	if (builder.running () || solver.running ()) return;
	std::string exe = home + "/env/bin/" + SYSTEM + "/solve" + EXE, err;
	if (!fileExists (exe)) { fl_alert (tr ("This is not here:\n%s\n\nIt comes with MK1_81: keep churrera81 in its folder, next to src."), exe.c_str ()); return; }
	if (isDirty () || !fileExists (editor->folder () + "/game.p") || !fileExists (editor->folder () + "/dev/game.map")) {
		solveAfter = true;
		build (false);
		if (!builder.running ()) solveAfter = false;
		return;
	}
	std::vector<std::string> v = {exe, "-", "."};
	for (auto &k : solverKeys ()) v.push_back (k);
	show (Node::BUILD);
	buildPage->clear ();
	buildPage->add (tr ("Looking for a way to win, playing the last thing built. It takes from seconds to several minutes.\n\n"));
	solverLeft.clear ();
	solverTold = false;
	if (!solver.start (v, editor->folder (), {}, err)) { fl_alert ("%s", err.c_str ()); return; }
	buildPage->busy (true);
	say (tr ("Looking for a way to win..."));
}

static void solved (int) {
	buildPage->busy (false);
	if (!solverTold) buildPage->add (tr ("\nStopped.\n"));
	say ("");
}

static void editMap (bool enemies) {
	std::string exe = home + "/env/bin/" + SYSTEM + "/aportador" + EXE, err;
	if (aportadorOpen || !mapError.empty ()) return;
	if (!fileExists (exe)) { fl_alert (tr ("Aportador is not in\n%s\n\nIt comes with MK1_81: keep churrera81 in its folder, next to src."), exe.c_str ()); return; }
	if (!map.isApor && fl_choice (tr ("The map and the enemies of this game are in text files.\nAportador needs its own project, map/mapa.apor. From now on, the map will be there.\n\nThe text files stay as mapa.txt.old and enems.txt.old"), tr ("Cancel"), tr ("Make the project"), nullptr) != 1) return;
	if (!freshBuild () || !save ()) return;
	if (!map.isApor && !convertMap (true)) return;
	std::vector<std::string> args = {"mapa.apor"};
	if (enemies) args.insert (args.begin (), "--ponedor");
	if (!aportador.start (exe, args, editor->folder () + "/map", err)) { fl_alert ("%s", err.c_str ()); return; }
	aportadorOpen = true;
	fillPage ();
}

static void cbUpdate (Fl_Widget *, void *) {
	const std::string &f = editor->folder ();
	if (skeleton.empty ()) { fl_alert (tr ("The engine is in the folder src of MK1_81, and I can't find it.\n\nPut churrera81 in the folder of MK1_81, next to src.")); return; }
	if (f == skeleton || f.compare (0, samples.size () + 1, samples + "/") == 0) { fl_message (tr ("This game is part of MK1_81: it comes with its engine.")); return; }
	if (builder.running () || fl_choice (tr ("Bring to this game the engine, comp.* and utils that are now in src?\n\nGraphics, map, script, configuration, custom code and screens.h stay as they are.\nThe files of the engine that were different stay as .old"), tr ("Cancel"), tr ("Bring them"), nullptr) != 1 || !save ()) return;
	std::string err;
	int n;
	bool ok = updateEngine (skeleton, f, n, err);
	screens->checkOutside ();
	if (!ok) fl_alert ("%s", err.c_str ());
	else say (tr ("The engine is up to date. Files changed: ") + std::to_string (n));
}

// --- The menus ---------------------------------------------------------------

static void cbOpen (Fl_Widget *, void *) {
	if (!leave ()) return;
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_DIRECTORY, tr ("The folder of a game: a copy of src, or one in games"));
	if (!f.empty ()) openFolder (f);
}
static void cbNew (Fl_Widget *, void *) {
	if (!leave ()) return;
	if (skeleton.empty ()) {
		fl_alert (tr ("A new game is a copy of the folder src of MK1_81, and I can't find it.\n\nPut churrera81 in the folder of MK1_81, next to src."));
		return;
	}
	const char *n = fl_input (tr ("Name of the game. A folder with this name will be made.\nLetters, numbers, - and _"), "mygame");
	if (!n || !*n) return;
	std::string name = n;
	for (unsigned char c : name) if (!isalnum (c) && c != '-' && c != '_') { fl_alert (tr ("Only letters without accents, numbers, - and _")); return; }
	// Next to the last one, not inside it
	std::string dir = editor->isOpen () ? editor->folder () : pref ("folder");
	dir = dir.rfind ('/') == std::string::npos ? home : dir.substr (0, dir.rfind ('/'));
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_DIRECTORY, (tr ("Where to put ") + name).c_str (), nullptr, nullptr, dir), err;
	if (f.empty ()) return;
	f += "/" + name;
	if (!newGame (skeleton, f, err)) { fl_alert ("%s", err.c_str ()); return; }
	if (openFolder (f) && !map.isApor && mapError.empty ()) convertMap (false);
}
static void cbSample (Fl_Widget *w, void *) { openFolder (samples + "/" + w->label ()); }
static void cbSave (Fl_Widget *, void *) { if (isDirty ()) save (); }
static void cbQuit (Fl_Widget *, void *) {
	// FLTK closes the window with Esc, which is also to close lists and bars
	if (Fl::event () == FL_SHORTCUT && Fl::event_key () == FL_Escape) return;
	if (leave ()) win->hide ();
}

static bool onScreens () { return shown == Node::TITLE || shown == Node::ENDING; }

static void cbExport (Fl_Widget *, void *) {
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_SAVE_FILE, tr ("Export to PNG"), "PNG\t*.png", onScreens () ? (screens->screen () ? "ending.png" : "title.png") : editor->sheet () ? "sprites.png" : "tiles.png"), err;
	if (!f.empty () && !(onScreens () ? screens->exportPng (f, err) : editor->exportPng (f, err))) fl_alert ("%s:\n%s", f.c_str (), err.c_str ());
}

static void cbImport (Fl_Widget *, void *) {
	std::string f = choose (Fl_Native_File_Chooser::BROWSE_FILE, tr ("Import from PNG"), "PNG\t*.png"), err;
	if (!f.empty () && !(onScreens () ? screens->importPng (f, err) : editor->importPng (f, err))) fl_alert ("%s:\n%s", f.c_str (), err.c_str ());
}

static void cbOp (Fl_Widget *, void *p) {
	GfxEditor::Op op = (GfxEditor::Op) (fl_intptr_t) p;
	if (onScreens ()) screens->apply (op); else editor->apply (op);
}
static void cbColour (Fl_Widget *, void *p) {
	int c = (int) (fl_intptr_t) p;
	if (onScreens ()) screens->colour (c); else editor->colour (c);
}
static void cbAbout (Fl_Widget *, void *) {
	fl_message_title (NAME);
	fl_message (tr ("%s\n\nThe companion application of MTE MK1_81,\nthe engine for ZX81 games.\n\nCopyleft 2026 The Mojon Twins. LGPLv3"), NAME);
}

static void button (int what) {
	switch (what) {
		case BuildPage::BUILD: build (false); break;
		case BuildPage::BUILD_RUN: build (true); break;
		case BuildPage::RUN: runGame (); break;
		case BuildPage::WIN: solve (); break;
		case BuildPage::STOP: runAfter = solveAfter = false; builder.stop (); solver.stop (); break;
	}
}

static void makeMenu () {
	auto add = [] (const char *l, int key, Fl_Callback *cb, fl_intptr_t p = 0, int flags = 0) {
		std::string t = trPath (l);
		menu->add (t.c_str (), key, cb, (void *) p, flags);
		menuNames [t [0] == '/' ? t.substr (1) : t] = l;
	};
	menuNames.clear ();
	add ("&File/&New game...", FL_CTRL + 'n', cbNew);
	add ("&File/&Open...", FL_CTRL + 'o', cbOpen);
	add ("&File/&Save", FL_CTRL + 's', cbSave, 0, FL_MENU_DIVIDER);
	add ("&File/&Import from PNG...", 0, cbImport);
	add ("&File/&Export to PNG...", FL_CTRL + 'e', cbExport, 0, FL_MENU_DIVIDER);
	add ("&File/S&ettings...", 0, cbSettings, 0, FL_MENU_DIVIDER);
	add ("&File/&Quit", FL_CTRL + 'q', cbQuit);
	add ("&Edit/&Undo", FL_CTRL + 'z', [] (Fl_Widget *, void *) { if (onScreens ()) screens->undo (); else editor->undo (); });
	add ("&Edit/&Redo", FL_CTRL + 'y', [] (Fl_Widget *, void *) { if (onScreens ()) screens->redo (); else editor->redo (); }, 0, FL_MENU_DIVIDER);
	add ("&Edit/&Copy", FL_CTRL + 'c', [] (Fl_Widget *, void *) { if (onScreens ()) screens->copy (); else editor->copy (); });
	add ("&Edit/&Paste", FL_CTRL + 'v', [] (Fl_Widget *, void *) { if (onScreens ()) screens->paste (); else editor->paste (); }, 0, FL_MENU_DIVIDER);
	add ("&Edit/Flip left and right", 'h', cbOp, GfxEditor::FLIP_H);
	add ("&Edit/Flip up and down", 'v', cbOp, GfxEditor::FLIP_V);
	add ("&Edit/Invert", 'i', cbOp, GfxEditor::INVERT);
	add ("&Edit/Move left", FL_CTRL + FL_Left, cbOp, GfxEditor::LEFT);
	add ("&Edit/Move right", FL_CTRL + FL_Right, cbOp, GfxEditor::RIGHT);
	add ("&Edit/Move up", FL_CTRL + FL_Up, cbOp, GfxEditor::UP);
	add ("&Edit/Move down", FL_CTRL + FL_Down, cbOp, GfxEditor::DOWN);
	add ("&Edit/Clear", FL_Delete, cbOp, GfxEditor::CLEAR);
	add ("&Tools/Tiles", 't', [] (Fl_Widget *, void *) { show (Node::TILES); });
	add ("&Tools/Sprites", 's', [] (Fl_Widget *, void *) { show (Node::SPRITES); }, 0, FL_MENU_DIVIDER);
	add ("&Tools/Characters", 'c', [] (Fl_Widget *, void *) { if (onScreens ()) screens->tool (ScreenEditor::CHARACTERS); else editor->tool (GfxEditor::CHARACTERS); });
	add ("&Tools/Paint", 'p', [] (Fl_Widget *, void *) { if (onScreens ()) screens->tool (ScreenEditor::PAINT); else editor->tool (GfxEditor::PAINT); });
	add ("&Tools/Paint black", 'b', cbColour, BLACK);
	add ("&Tools/Paint white", 'w', cbColour, WHITE);
	add ("&Tools/Paint grey", 'g', cbColour, GREY);
	add ("&Game/&Build", FL_F + 5, [] (Fl_Widget *, void *) { build (false); });
	add ("&Game/Build and &run", FL_F + 6, [] (Fl_Widget *, void *) { build (true); });
	add ("&Game/Run", FL_F + 7, [] (Fl_Widget *, void *) { runGame (); });
	add ("&Game/Can it be &won?", FL_F + 8, [] (Fl_Widget *, void *) { solve (); }, 0, FL_MENU_DIVIDER);
	add ("&Game/Edit the &map", FL_F + 2, [] (Fl_Widget *, void *) { show (Node::MAP); editMap (false); });
	add ("&Game/&Enemies and objects", FL_F + 3, [] (Fl_Widget *, void *) { show (Node::MAP); editMap (true); }, 0, FL_MENU_DIVIDER);
	add ("&Game/&Update the engine...", 0, cbUpdate);
	add ("&Help/&About...", 0, cbAbout);
}

static void makeWelcome (int x, int y, int w, int h) {
	welcome = new Fl_Group (x, y, w, h);
	int bw = 320, bx = x + (w - bw) / 2, by = y + 60;
	Fl_Box *b = new Fl_Box (x, by, w, 40, NAME);
	b->labelfont (FL_HELVETICA_BOLD);
	b->labelsize (28);
	b = new Fl_Box (x, by + 42, w, 24, tr ("Make a new game, or open one you have."));
	b->labelsize (14);
	by += 90;
	if (skeleton.empty ()) {
		b = new Fl_Box (x, by - 24, w, 20, tr ("To make new ones, this program has to be in the folder of MK1_81, next to src."));
		b->labelcolor (errorColour ());
		by += 14;
	}
	Fl_Button *k = new Fl_Button (bx, by, bw, 36, tr ("New game..."));
	k->callback (cbNew);
	k = new Fl_Button (bx, by + 44, bw, 36, tr ("Open a game..."));
	k->callback (cbOpen);
	by += 100;

	// The sample games, if they are here
	std::vector<std::string> v;
	for (auto &s : subfolders (samples)) if (v.size () < 6 && fileExists (samples + "/" + s + "/gfx/tiles.txt")) v.push_back (s);
	if (!v.empty ()) {
		new Fl_Box (x, by, w, 24, tr ("Or see how these are made:"));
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

static void makeProject (int x, int y, int w, int h) {
	const int TREE = 200;
	project = new Fl_Group (x, y, w, h);
	Fl_Group *left = new Fl_Group (x, y, TREE, h);
	tree = new Fl_Tree (x + 6, y + 6, TREE - 6, h - 78);
	tree->item_labelsize (14);
	tree->linespacing (4);
	tree->selectmode (FL_TREE_SELECT_SINGLE);
	tree->clear_visible_focus ();			// The keys are for the page
	tree->callback ([] (Fl_Widget *, void *) {
		if (tree->callback_reason () != FL_TREE_REASON_SELECTED) return;
		for (auto &n : nodes) if (n.item == tree->callback_item ()) { Node c = n; show (c); return; }
		// A group: it opens and closes
		if (tree->callback_item () != tree->root ()) { tree->callback_item ()->open_toggle (); tree->deselect (tree->callback_item (), 0); tree->redraw (); }
	});
	smallBar = new MemoryBar (x + 6, y + h - 66, TREE - 6, 22);
	smallBar->tooltip (tr ("The 16K, from the last build. Click to see more"));
	smallBar->callback ([] (Fl_Widget *, void *) { show (Node::BUILD); });
	Fl_Button *b = new Fl_Button (x + 6, y + h - 36, inSpanish () ? 72 : 84, 30, tr ("Build"));
	if (inSpanish ()) b->labelsize (12);
	b->tooltip (tr ("It saves everything first. F5"));
	b->clear_visible_focus ();
	b->callback ([] (Fl_Widget *, void *) { build (false); });
	b = new Fl_Button (b->x () + b->w () + 6, y + h - 36, x + TREE - (b->x () + b->w () + 6), 30, tr ("Build and run"));
	if (inSpanish ()) b->labelsize (12);
	b->tooltip ("F6");
	b->clear_visible_focus ();
	b->callback ([] (Fl_Widget *, void *) { build (true); });
	left->resizable (tree);
	left->end ();

	Fl_Group *right = new Fl_Group (x + TREE, y, w - TREE, h);
	int px = x + TREE, pw = w - TREE;
	editor = new GfxEditor (px, y, pw, h);
	settingsPage = new SettingsPage (px, y, pw, h);
	behavioursPage = new BehavioursPage (px, y, pw, h);
	mapPage = new MapPage (px, y, pw, h);
	buildPage = new BuildPage (px, y, pw, h);
	screens = new ScreenEditor (px, y, pw, h);
	codePage = new Fl_Group (px, y, pw, h);
	codePage->end ();
	scriptPage = new Fl_Group (px, y, pw, h);
	scriptPage->end ();
	right->end ();
	project->resizable (right);
	project->end ();
	editor->onChange = [] () {
		// The sheet can also be changed in the editor
		Node::Kind k = editor->sheet () == GfxEditor::SPRITES ? Node::SPRITES : Node::TILES;
		if ((shown == Node::TILES || shown == Node::SPRITES) && shown != k) { shown = k; for (auto &n : nodes) if (n.kind == k) selectNode (n); }
		title ();
	};
	editor->onStatus = say;
	settingsPage->onChange = behavioursPage->onChange = screens->onChange = title;
	screens->onStatus = say;
	mapPage->onEdit = editMap;
	buildPage->onButton = button;
	buildPage->onLine = lineOfLog;
	builder.onOutput = [] (const std::string &s) { buildPage->add (s); };
	builder.onExit = built;
	solver.onOutput = solverSays;
	solver.onExit = solved;
}

// Everything again, with another language or another look. There is nothing to save
static void rebuild (void *) {
	std::string f = editor->folder ();
	Node::Kind was = shown;
	bool map = aportadorOpen;
	int page = shownPage;
	leaveEditors ();
	shown = Node::NONE;
	applyLook ();
	menu->clear ();
	all->clear ();
	all->begin ();
	makeWelcome (all->x (), all->y (), all->w (), all->h ());
	makeProject (all->x (), all->y (), all->w (), all->h ());
	all->end ();
	makeMenu ();
	if (!f.empty () && openFolder (f)) {
		aportadorOpen = map;
		for (auto &n : nodes) if (n.kind == was && (was != Node::SETTINGS || n.n == page)) { Node k = n; show (k); break; }
	}
	menuState ();
	title ();
	win->redraw ();
}

static int events (int e, Fl_Window *w) {
	int r = Fl::handle_ (e, w);
	if (e == FL_FOCUS && w == win && !Fl::modal ()) checkOutside ();
	return r;
}

static int commandLine (char **argv) {
	std::string err, what = argv [3], op = argv [2];
	bool ok = editor->open (argv [1], err);
	editor->sheet (what == "sprites" ? GfxEditor::SPRITES : GfxEditor::TILES);
	if (ok && (what == "title" || what == "ending")) {
		screens->open (argv [1]);
		screens->screen (what == "title" ? ScreenEditor::TITLE : ScreenEditor::ENDING);
		if (ok && op == "--export-png") ok = screens->exportPng (argv [4], err);
		else if (ok && op == "--import-png") ok = screens->importPng (argv [4], err) && screens->save (err);
		else if (ok) { ok = false; err = tr ("unknown option ") + op; }
	} else if (ok && op == "--export-png") ok = editor->exportPng (argv [4], err);
	else if (ok && op == "--import-png") ok = editor->importPng (argv [4], err) && editor->save (err);
	else if (ok) { ok = false; err = tr ("unknown option ") + op; }
	if (!ok) fprintf (stderr, "churrera81: %s\n", err.c_str ());
	return ok ? 0 : 1;
}

int main (int argc, char **argv) {
	Fl::args_to_utf8 (argc, argv);			// On Windows they come in another code
	Fl::scheme ("gtk+");
	Fl::get_system_colors ();
	applyLook ();
	Fl::visual (FL_DOUBLE | FL_RGB);
	fl_message_title_default (NAME);

	// The folders of MK1_81, if the program is there
	home = programFolder ();
	if (fileExists (home + "/src/gfx/tiles.txt") && fileExists (home + "/src/dev/engine.h")) skeleton = home + "/src";
	samples = home + "/games";

	const int W = 1460, H = 760;
	win = new Fl_Double_Window (W, H, NAME);
	menu = new Fl_Menu_Bar (0, 0, W, 26);
	menu->box (FL_FLAT_BOX);
	menu->menu_box (FL_BORDER_BOX);			// Or they would be flat too
	all = new Fl_Group (0, 26, W, H - 50);
	makeWelcome (0, 26, W, H - 50);
	makeProject (0, 26, W, H - 50);
	project->hide ();
	all->end ();
	status = new Fl_Box (0, H - 24, W, 24);
	status->box (FL_FLAT_BOX);
	status->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	status->labelsize (12);
	win->end ();
	win->resizable (all);
	win->size_range (1200, 560);

	// It has to fit in the screen, with its title and the bar of the system
	int sx, sy, sw, sh;
	Fl::screen_work_area (sx, sy, sw, sh);
	int ww = std::min (W, sw - 16), wh = std::min (H, sh - 48);
	win->resize (sx + (sw - ww) / 2, sy + 32 + (sh - 40 - wh) / 2, ww, wh);
	win->callback (cbQuit);
	makeMenu ();

	if (argc == 5) return commandLine (argv);

	ScaleTile::store () = [] (const std::string &k, const std::string &v) { setPref (("pane_" + k).c_str (), v); };
	ScaleTile::load () = [] (const std::string &k) { return pref (("pane_" + k).c_str ()); };
	win->show (1, argv);
	setTheme (darkTheme ());					// show () has read the ones of the system again
	Fl::event_dispatch (events);

	if (argc > 1) openFolder (argv [1]);
	else if (!pref ("folder").empty ()) openFolder (pref ("folder"), true);
	menuState ();
	title ();
	Fl::add_timeout (0.7, watch);
	return Fl::run ();
}

static bool systemInSpanish () {
	#ifdef _WIN32
		return (GetUserDefaultUILanguage () & 0x3FF) == LANG_SPANISH;
	#else
		for (const char *n : {"LC_ALL", "LC_MESSAGES", "LANG"}) if (const char *v = getenv (n)) if (*v) return strncmp (v, "es", 2) == 0;
		return false;
	#endif
}
