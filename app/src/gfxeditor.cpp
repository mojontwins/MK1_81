// gfxeditor.cpp - See gfxeditor.h
// Copyleft 2026 The Mojon Twins

#include "gfxeditor.h"
#include "files.h"
#include "i18n.h"
#include "look.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Light_Button.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Toggle_Button.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

static const Fl_Color MARK = 0xFF8C0000;		// Orange: the chosen one
static const Fl_Color GRID = 0x4A90D900;		// Blue: the characters
static const Fl_Color GRID2 = 0x8090A000;		// The dots
static const int SHEET_COLS = 4, SHEET_CELL = 64, SHEET_W = 74, SHEET_H = 92;

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

// Pixels in grey levels, a byte each, and how many times each is drawn
struct Pixels {
	int w, h;
	std::vector<uint8_t> v;
	Pixels (int w_, int h_) : w (w_), h (h_), v (w_ * h_, 255) {}

	void character (int code, int x, int y, int scale) {
		for (int j = 0; j < 8 * scale; j ++) for (int i = 0; i < 8 * scale; i ++)
			v [(y + j) * w + x + i] = charPixel (code, i / scale, j / scale) ? 0 : 255;
	}
	void cell (const Cell &c, int x, int y, int scale) {
		for (int i = 0; i < 16; i ++) character (c [i], x + (i & 3) * 8 * scale, y + (i >> 2) * 8 * scale, scale);
	}
	void draw (int x, int y) const { fl_draw_image (v.data (), x, y, w, h, 1); }
};

static std::string hex (int code) {
	char b [8];
	snprintf (b, sizeof b, "%02X", code);
	return b;
}

static std::string readAll (const std::string &file) {
	std::string t;
	readFile (file, t);
	return t;
}

// ---------------------------------------------------------------------------
// What is being edited
// ---------------------------------------------------------------------------

struct Doc {
	GfxFile file;
	std::string saved;						// The file as it is in the disk
	int sel = 0;
	std::vector<std::vector<Cell>> undos, redos;

	bool dirty () const { return file.text () != saved; }
	void before () {						// Something is going to change
		undos.push_back (file.cells);
		if (undos.size () > 500) undos.erase (undos.begin ());
		redos.clear ();
	}
	void unneeded () { if (!undos.empty () && undos.back () == file.cells) undos.pop_back (); }
};

class Canvas;
class Palette;
class Sheet;
class Preview;

struct GfxEditor::Impl {
	GfxEditor *ed = nullptr;
	std::string folder;
	Doc docs [2];
	int which = TILES;
	Tool tool = CHARACTERS;
	int code = 0x80, colour = BLACK;
	Cell clip = filled (0x80);
	bool hasClip = false, grid = true;
	std::map<std::string, bool> options;	// config.h: which #defines are on

	Canvas *canvas = nullptr;
	Palette *palette = nullptr;
	Sheet *sheetView = nullptr;
	Fl_Scroll *scroll = nullptr;
	Preview *preview = nullptr;
	Fl_Button *tabs [2], *tools [2], *colours [3];
	Fl_Box *name = nullptr;

	Doc &doc () { return docs [which]; }
	Cell *cell () { return doc ().sel < (int) doc ().file.cells.size () ? &doc ().file.cells [doc ().sel] : nullptr; }
	bool on (const char *o) const { auto i = options.find (o); return i != options.end () && i->second; }

	std::string label (int sheet, int n) const;
	std::vector<int> frames (int n) const;
	void changed ();						// Cells
	void refresh ();						// Everything
	void select (int n);
	void status (const std::string &s) { if (ed->onStatus) ed->onStatus (s); }
	void readConfig ();
};

void GfxEditor::Impl::readConfig () {
	options.clear ();
	std::stringstream s (readAll (folder + "/dev/config.h"));
	std::string l;
	while (std::getline (s, l)) {
		char n [80];
		if (sscanf (l.c_str (), "#define %79s", n) == 1) options [n] = true;
	}
}

// What the engine uses each cell for
std::string GfxEditor::Impl::label (int sheet, int n) const {
	if (sheet == TILES) {
		switch (n) {
			case 0: return tr ("back");
			case 14: return on ("PLAYER_PUSH_BOXES") ? tr ("box") : "";
			case 15: return on ("DEACTIVATE_KEYS") ? "" : tr ("lock");
			case 16: return tr ("refill");
			case 17: return on ("DEACTIVATE_OBJECTS") ? "" : tr ("object");
			case 18: return on ("DEACTIVATE_KEYS") ? "" : tr ("key");
		}
		return "";
	}

	static const char *side [] = {"right 1", "right 2", "right 3", "air right", "left 1", "left 2", "left 3", "air left"};
	static const char *top [] = {"right 1", "right 2", "left 1", "left 2", "up 1", "up 2", "down 1", "down 2"};
	if (n < 8) {
		if (!on ("PLAYER_MOGGY_STYLE")) return tr (side [n]);
		return n > 3 && on ("FAKE_SIDE_VIEW") ? "" : tr (top [n]);
	}
	if (n < 14) return tr ("enemy ") + std::to_string (n / 2 - 3);
	if (n < 16) return tr ("platform");
	int dead = on ("ENABLE_CUSTOM_ENEMS") ? 22 : on ("ENABLE_FANTIES") ? 18 : 16;
	if (n == dead) return tr ("killed");
	if (n < dead) return n < 18 && on ("ENABLE_FANTIES") ? tr ("fanty") : tr ("enemy ") + std::to_string (n / 2 - 3);
	return "";
}

// The steps of the movement cell n is part of
std::vector<int> GfxEditor::Impl::frames (int n) const {
	if (which == TILES) {
		if (on ("ENABLE_ANIMATED_TILES") && n >= 10 && n < 14) return {n & ~1, n | 1};
		return {n};
	}
	std::vector<int> f;
	if (n < 8 && !on ("PLAYER_MOGGY_STYLE")) {
		if ((n & 3) == 3) return {n};
		f = {n & 4, (n & 4) + 1, (n & 4) + 2, (n & 4) + 1};
	} else if (label (which, n) == tr ("killed")) return {n};
	else f = {n & ~1, n | 1};
	for (int i : f) if (i >= (int) docs [which].file.cells.size ()) return {n};
	return f;
}

// ---------------------------------------------------------------------------
// The cell being edited
// ---------------------------------------------------------------------------

class Canvas : public Fl_Widget {
	GfxEditor::Impl *d;
	int hx = -1, hy = -1;					// Dot under the mouse, 0 to 7
	int button = 0;							// Which one is painting

	int zoom () const { return std::max (1, std::min (w (), h ()) / 32); }
	int side () const { return zoom () * 32; }
	int left () const { return x () + (w () - side ()) / 2; }
	int top () const { return y () + (h () - side ()) / 2; }

	bool dotAt (int px, int py, int &dx, int &dy) const {
		int s = zoom () * 4;
		dx = px < left () ? -1 : (px - left ()) / s;
		dy = py < top () ? -1 : (py - top ()) / s;
		return dx >= 0 && dy >= 0 && dx < 8 && dy < 8;
	}

	// What the character with this dot becomes
	int result (const Cell &c, int dx, int dy, int b) const {
		int i = (dy >> 1) * 4 + (dx >> 1);
		if (d->tool == GfxEditor::CHARACTERS) return d->code;
		int col = d->colour;
		if (b == FL_RIGHT_MOUSE) col = col == WHITE ? BLACK : WHITE;
		return paintDot (c [i], (dy & 1) * 2 + (dx & 1), col);
	}

	void paint (int dx, int dy) {
		Cell *c = d->cell ();
		if (!c || dx < 0 || dy < 0 || dx > 7 || dy > 7) return;
		int i = (dy >> 1) * 4 + (dx >> 1), r = result (*c, dx, dy, button);
		if (goodCode (r) && (*c) [i] != r) { (*c) [i] = (uint8_t) r; d->changed (); }
	}

	void pick (int dx, int dy);

public:
	void tell ();
	Canvas (int x, int y, int w, int h, GfxEditor::Impl *d_) : Fl_Widget (x, y, w, h), d (d_) {}

	void draw () override {
		fl_rectf (x (), y (), w (), h (), FL_BACKGROUND_COLOR);
		const Cell *c = d->cell ();
		if (!c) return;

		int z = zoom (), l = left (), t = top ();
		Cell show = *c;
		int hi = -1, code = 0;
		if (hx >= 0 && !button) {
			hi = (hy >> 1) * 4 + (hx >> 1);
			code = result (*c, hx, hy, FL_LEFT_MOUSE);
			show [hi] = (uint8_t) code;
		}
		Pixels p (side (), side ());
		p.cell (show, 0, 0, z);
		p.draw (l, t);

		if (d->grid) {
			if (d->tool == GfxEditor::PAINT) {
				fl_color (GRID2);
				fl_line_style (FL_DOT);
				for (int i = 1; i < 8; i += 2) { fl_xyline (l, t + i * z * 4, l + side () - 1); fl_yxline (l + i * z * 4, t, t + side () - 1); }
				fl_line_style (0);
			}
			fl_color (GRID);
			for (int i = 0; i <= 4; i ++) { fl_xyline (l, t + i * z * 8, l + side ()); fl_yxline (l + i * z * 8, t, t + side ()); }
		}

		if (hi >= 0) {
			// Around what a click would change
			int x0 = (hi & 3) * 2, y0 = (hi >> 2) * 2, x1 = x0 + 2, y1 = y0 + 2, a [4], b [4];
			if (d->tool == GfxEditor::PAINT && charToDots ((*c) [hi], a) && charToDots (code, b)) {
				bool up = a [0] != b [0] || a [1] != b [1] || hy == y0, down = a [2] != b [2] || a [3] != b [3] || hy > y0;
				bool two = d->colour == GREY || b [0] == GREY || b [2] == GREY;
				if (!up) y0 ++;
				if (!down) y1 --;
				if (!two) { x0 = hx; x1 = hx + 1; y0 = hy; y1 = hy + 1; }
			}
			fl_color (MARK);
			fl_line_style (FL_SOLID, 3);
			fl_rect (l + x0 * z * 4, t + y0 * z * 4, (x1 - x0) * z * 4 + 1, (y1 - y0) * z * 4 + 1);
			fl_line_style (0);
		}
	}

	int handle (int e) override {
		int dx, dy;
		switch (e) {
			case FL_ENTER:
			case FL_MOVE:
				if (!dotAt (Fl::event_x (), Fl::event_y (), dx, dy)) dx = dy = -1;
				if (dx != hx || dy != hy) { hx = dx; hy = dy; tell (); redraw (); }
				return 1;
			case FL_LEAVE: hx = hy = -1; d->status (""); redraw (); return 1;
			case FL_PUSH:
				if (!dotAt (Fl::event_x (), Fl::event_y (), dx, dy) || !d->cell ()) return 1;
				if (Fl::event_state (FL_ALT | FL_CTRL) || (d->tool == GfxEditor::CHARACTERS && Fl::event_button () != FL_LEFT_MOUSE)) {
					pick (dx, dy);
					return 1;
				}
				if (Fl::event_button () == FL_MIDDLE_MOUSE) return 1;
				button = Fl::event_button ();
				hx = dx; hy = dy;
				d->doc ().before ();
				paint (dx, dy);
				redraw ();
				return 1;
			case FL_DRAG: {
				if (!button) return 1;
				dotAt (Fl::event_x (), Fl::event_y (), dx, dy);
				// All the dots on the way
				int n = std::max (abs (dx - hx), abs (dy - hy));
				for (int i = 1; i <= n; i ++) paint (hx + (dx - hx) * i / n, hy + (dy - hy) * i / n);
				hx = dx; hy = dy;
				return 1;
			}
			case FL_RELEASE:
				if (button) {
					button = 0;
					d->doc ().unneeded ();
					if (!dotAt (Fl::event_x (), Fl::event_y (), hx, hy)) hx = hy = -1;
					tell ();
					redraw ();
					if (d->ed->onChange) d->ed->onChange ();
				}
				return 1;
		}
		return Fl_Widget::handle (e);
	}
};

// ---------------------------------------------------------------------------
// The 128 characters
// ---------------------------------------------------------------------------

class Palette : public Fl_Widget {
	GfxEditor::Impl *d;
	int s () const { return std::max (1, std::min (w () / 128, h () / 64)); }
	int at (int px, int py) const {
		int c = (px - x ()) / (8 * s ()), r = (py - y ()) / (8 * s ());
		if (px < x () || py < y () || c > 15 || r > 7) return -1;
		int n = r * 16 + c;
		return n < 64 ? n : n + 64;
	}

public:
	Palette (int x, int y, int w, int h, GfxEditor::Impl *d_) : Fl_Widget (x, y, w, h), d (d_) {}

	void draw () override {
		fl_rectf (x (), y (), w (), h (), FL_BACKGROUND_COLOR);
		int k = s () * 8;
		Pixels p (k * 16, k * 8);
		for (int n = 0; n < 128; n ++) p.character (n < 64 ? n : n + 64, n % 16 * k, n / 16 * k, s ());
		p.draw (x (), y ());
		fl_color (GRID);
		for (int i = 0; i <= 16; i ++) fl_yxline (x () + i * k, y (), y () + 8 * k);
		for (int i = 0; i <= 8; i ++) fl_xyline (x (), y () + i * k, x () + 16 * k);
		if (d->tool == GfxEditor::CHARACTERS) {
			int n = d->code < 64 ? d->code : d->code - 64;
			fl_color (MARK);
			fl_line_style (FL_SOLID, 3);
			fl_rect (x () + n % 16 * k, y () + n / 16 * k, k + 1, k + 1);
			fl_line_style (0);
		}
	}

	int handle (int e) override {
		int n = at (Fl::event_x (), Fl::event_y ());
		switch (e) {
			case FL_ENTER: return 1;
			case FL_LEAVE: d->status (""); return 1;
			case FL_MOVE: d->status (n < 0 ? "" : tr ("Character ") + hex (n)); return 1;
			case FL_PUSH:
			case FL_DRAG:
				if (n >= 0) { d->code = n; d->ed->tool (GfxEditor::CHARACTERS); }
				return 1;
		}
		return Fl_Widget::handle (e);
	}
};

void Canvas::pick (int dx, int dy) {
	int code = (*d->cell ()) [(dy >> 1) * 4 + (dx >> 1)], dots [4];
	if (d->tool == GfxEditor::PAINT && charToDots (code, dots)) d->ed->colour (dots [(dy & 1) * 2 + (dx & 1)]);
	else { d->code = code; d->ed->tool (GfxEditor::CHARACTERS); }
}

void Canvas::tell () {
	const Cell *c = d->cell ();
	if (!c || hx < 0 || hy < 0 || hx > 7 || hy > 7) { d->status (""); return; }
	int i = (hy >> 1) * 4 + (hx >> 1), code = (*c) [i], r = result (*c, hx, hy, FL_LEFT_MOUSE), a [4], b [4];
	std::string s = tr ("Character ") + std::to_string (hx >> 1) + ", " + std::to_string (hy >> 1) + ": " + hex (code);
	if (r != code) s += tr (". A click makes it ") + hex (r);
	if (d->tool == GfxEditor::PAINT && r != code) {
		int other = 2 - (hy & 1) * 2;
		if (!charToDots (code, a)) s += tr (", and the letter goes");
		else if (charToDots (r, b) && (a [other] != b [other] || a [other + 1] != b [other + 1])) s += tr (": with grey, the other half has to be of one colour");
	}
	d->status (s);
}

// ---------------------------------------------------------------------------
// All the cells
// ---------------------------------------------------------------------------

class Sheet : public Fl_Widget {
	GfxEditor::Impl *d;
	int at (int px, int py) const {
		int c = (px - x ()) / SHEET_W, r = (py - y ()) / SHEET_H, n = r * SHEET_COLS + c;
		return px < x () || py < y () || c >= SHEET_COLS || n >= (int) d->doc ().file.cells.size () ? -1 : n;
	}

public:
	Sheet (int x, int y, int w, int h, GfxEditor::Impl *d_) : Fl_Widget (x, y, w, h), d (d_) {}

	void draw () override {
		fl_rectf (x (), y (), w (), h (), FL_BACKGROUND_COLOR);
		const auto &cells = d->doc ().file.cells;
		fl_font (FL_HELVETICA, 11);
		for (int n = 0; n < (int) cells.size (); n ++) {
			int cx = x () + n % SHEET_COLS * SHEET_W + 5, cy = y () + n / SHEET_COLS * SHEET_H + 5;
			if (!fl_not_clipped (cx - 5, cy - 5, SHEET_W, SHEET_H)) continue;
			Pixels p (SHEET_CELL, SHEET_CELL);
			p.cell (cells [n], 0, 0, SHEET_CELL / 32);
			p.draw (cx, cy);
			bool sel = n == d->doc ().sel;
			fl_color (sel ? MARK : fl_inactive (FL_FOREGROUND_COLOR));
			fl_line_style (FL_SOLID, sel ? 3 : 1);
			fl_rect (cx - 2, cy - 2, SHEET_CELL + 4, SHEET_CELL + 4);
			fl_line_style (0);
			std::string l = d->label (d->which, n);
			fl_color (FL_FOREGROUND_COLOR);
			fl_draw ((std::to_string (n) + (l.empty () ? "" : " " + l)).c_str (), cx - 4, cy + SHEET_CELL + 2, SHEET_W - 2, 16, FL_ALIGN_CENTER | FL_ALIGN_CLIP);
		}
	}

	int handle (int e) override {
		if (e == FL_PUSH) {
			int n = at (Fl::event_x (), Fl::event_y ());
			if (n >= 0) d->select (n);
			return 1;
		}
		return Fl_Widget::handle (e);
	}
};

// ---------------------------------------------------------------------------
// How it looks: over the background, and moving
// ---------------------------------------------------------------------------

class Preview : public Fl_Widget {
	GfxEditor::Impl *d;
	unsigned step = 0;
	static void tick (void *p) {
		Preview *v = (Preview *) p;
		v->step ++;
		if (v->d->frames (v->d->doc ().sel).size () > 1) v->redraw ();
		Fl::repeat_timeout (0.24, tick, p);
	}

public:
	Preview (int x, int y, int w, int h, GfxEditor::Impl *d_) : Fl_Widget (x, y, w, h), d (d_) { Fl::add_timeout (0.24, tick, this); }
	~Preview () { Fl::remove_timeout (tick, this); }

	void draw () override {
		fl_rectf (x (), y (), w (), h (), FL_BACKGROUND_COLOR);
		const Cell *c = d->cell ();
		if (!c) return;
		int s = std::max (1, std::min (w (), h ()) / 96);
		Pixels p (96 * s, 96 * s);
		std::vector<int> f = d->frames (d->doc ().sel);
		const Cell &now = d->doc ().file.cells [f [step % f.size ()]];
		const auto &tiles = d->docs [GfxEditor::TILES].file.cells;
		for (int i = 0; i < 9; i ++) p.cell (d->which == GfxEditor::TILES ? now : tiles.empty () ? filled (0x80) : tiles [0], i % 3 * 32 * s, i / 3 * 32 * s, s);
		if (d->which == GfxEditor::SPRITES) p.cell (now, 32 * s, 32 * s, s);
		p.draw (x (), y ());
	}
};

// ---------------------------------------------------------------------------
// Everything together
// ---------------------------------------------------------------------------

void GfxEditor::Impl::changed () {
	canvas->redraw ();
	sheetView->redraw ();
	preview->redraw ();
}

void GfxEditor::Impl::refresh () {
	Doc &dc = doc ();
	int n = (int) dc.file.cells.size ();
	dc.sel = std::max (0, std::min (dc.sel, n - 1));
	for (int i = 0; i < 2; i ++) { tabs [i]->value (i == which); tools [i]->value (i == tool); }
	for (int i = 0; i < 3; i ++) colours [i]->value (tool == PAINT && colour == i);
	int rows = (n + SHEET_COLS - 1) / SHEET_COLS;
	sheetView->size (SHEET_COLS * SHEET_W, std::max (1, rows * SHEET_H));
	std::string l = label (which, dc.sel);
	name->copy_label (n ? ((which == TILES ? tr ("Tile ") : tr ("Sprite cell ")) + std::to_string (dc.sel) + (l.empty () ? "" : ": " + l)).c_str () : "");
	canvas->tell ();
	ed->redraw ();
	if (ed->onChange) ed->onChange ();
}

void GfxEditor::Impl::select (int n) {
	doc ().sel = n;
	refresh ();

	// In sight
	int top = n / SHEET_COLS * SHEET_H, pos = scroll->yposition ();
	if (top < pos) scroll->scroll_to (0, top);
	else if (top + SHEET_H > pos + scroll->h ()) scroll->scroll_to (0, top + SHEET_H - scroll->h ());
}

static GfxEditor::Impl *impl (Fl_Widget *, void *p) { return (GfxEditor::Impl *) p; }

GfxEditor::GfxEditor (int X, int Y, int W, int H) : Fl_Group (X, Y, W, H), d (new Impl) {
	const int left = SHEET_COLS * SHEET_W + 18, right = 396, M = 10;
	d->ed = this;

	// Left
	Fl_Group *l = new Fl_Group (X, Y, left + M, H);
	static const char *names [] = {"&Tiles", "&Sprites"};
	for (int i = 0; i < 2; i ++) {
		Fl_Button *b = d->tabs [i] = new Fl_Toggle_Button (X + M + i * 100, Y + M, 98, 26, tr (names [i]));
		if (darkTheme ()) b->selection_color (FL_SELECTION_COLOR);
		b->callback ([] (Fl_Widget *w, void *p) { Impl *d = impl (w, p); d->ed->sheet (w == d->tabs [1]); }, d);
		b->clear_visible_focus ();
	}
	Fl_Button *b;
	b = new Fl_Button (X + M + 210, Y + M, 30, 26, "@+");
	b->tooltip (tr ("Add a new one, at the end"));
	b->callback ([] (Fl_Widget *w, void *p) { impl (w, p)->ed->addCell (); }, d);
	b->clear_visible_focus ();
	b = new Fl_Button (X + M + 244, Y + M, 30, 26, "@line");
	b->tooltip (tr ("Remove the last one"));
	b->callback ([] (Fl_Widget *w, void *p) { impl (w, p)->ed->removeLast (); }, d);
	b->clear_visible_focus ();
	d->scroll = new Fl_Scroll (X + M, Y + 46, left - M + 8, H - 46 - M);
	d->scroll->type (Fl_Scroll::VERTICAL_ALWAYS);
	d->scroll->box (FL_FLAT_BOX);
	d->sheetView = new Sheet (X + M, Y + 46, SHEET_COLS * SHEET_W, 1, d);
	d->scroll->end ();
	l->resizable (d->scroll);
	l->end ();

	// Middle
	int cx = X + left + 2 * M, cw = W - left - right - 4 * M;
	Fl_Group *m = new Fl_Group (cx, Y, cw, H);
	Fl_Group *bar = new Fl_Group (cx, Y + M, cw, 26);
	static const char *toolNames [] = {"&Characters", "&Paint"};
	static const char *toolTips [] = {"Left button: puts the character chosen in the palette\nRight button: takes the one there", "Left button: paints dots\nRight button: with the other colour (black or white)\nCTRL + click: takes the colour"};
	for (int i = 0; i < 2; i ++) {
		b = d->tools [i] = new Fl_Toggle_Button (cx + i * 86, Y + M, i ? 54 : 84, 26, tr (toolNames [i]));
		if (darkTheme ()) b->selection_color (FL_SELECTION_COLOR);
		b->tooltip (tr (toolTips [i]));
		b->callback ([] (Fl_Widget *w, void *p) { Impl *d = impl (w, p); d->ed->tool (w == d->tools [1] ? PAINT : CHARACTERS); }, d);
		b->clear_visible_focus ();
	}
	static const char *colourNames [] = {"White", "Black", "Grey"};
	static const char *colourTips [] = {"White (W)", "Black (B)", "Grey (G). It paints two dots side by side,\nand the other two of the character have to be of one colour"};
	for (int i = 0; i < 3; i ++) {
		int k = i == WHITE ? 1 : i == BLACK ? 0 : 2;
		b = d->colours [i] = new Fl_Toggle_Button (cx + 150 + k * 52, Y + M, 50, 26, tr (colourNames [i]));
		if (darkTheme ()) b->selection_color (FL_SELECTION_COLOR);
		b->tooltip (tr (colourTips [i]));
		b->callback ([] (Fl_Widget *w, void *p) { Impl *d = impl (w, p); for (int i = 0; i < 3; i ++) if (w == d->colours [i]) d->ed->colour (i); }, d);
		b->clear_visible_focus ();
	}
	bar->resizable (nullptr);
	bar->end ();
	d->name = new Fl_Box (cx, Y + 42, cw, 22);
	d->name->labelfont (FL_HELVETICA_BOLD);
	d->name->align (FL_ALIGN_INSIDE | FL_ALIGN_CENTER);
	d->canvas = new Canvas (cx, Y + 66, cw, H - 66 - 46, d);
	Fl_Group *ops = new Fl_Group (cx, Y + H - 36, cw, 26);
	static const struct { const char *label, *tip; int op, w; } opList [] = {
		{"Flip @<->", "Flip left and right (H)", FLIP_H, 56}, {"Flip @8<->", "Flip up and down (V)", FLIP_V, 56}, {"Invert", "Black for white (I)", INVERT, 48},
		{"@<-", "Move one character (CTRL + cursors)", LEFT, 24}, {"@->", "Move one character (CTRL + cursors)", RIGHT, 24},
		{"@8->", "Move one character (CTRL + cursors)", UP, 24}, {"@2->", "Move one character (CTRL + cursors)", DOWN, 24}, {"Clear", "All black (DEL)", CLEAR, 46}};
	static struct OpData { Impl *d; int op; } *data = nullptr;
	data = new OpData [8];							// As long as the program
	int bx = cx;
	for (int i = 0; i < 8; i ++) {
		b = new Fl_Button (bx, Y + H - 36, opList [i].w, 26, tr (opList [i].label));
		b->tooltip (tr (opList [i].tip));
		data [i] = {d, opList [i].op};
		b->callback ([] (Fl_Widget *, void *p) { OpData *o = (OpData *) p; o->d->ed->apply ((Op) o->op); }, &data [i]);
		b->clear_visible_focus ();
		bx += opList [i].w + 2;
	}
	ops->resizable (nullptr);
	ops->end ();
	m->resizable (d->canvas);
	m->end ();

	// Right
	int rx = X + W - right;
	Fl_Group *r = new Fl_Group (rx, Y, right, H);
	Fl_Box *t = new Fl_Box (rx, Y + M, 256, 26, tr ("Characters"));
	t->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	d->palette = new Palette (rx, Y + 40, 385, 193, d);
	t = new Fl_Box (rx, Y + 246, 256, 22, tr ("In the game"));
	t->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	d->preview = new Preview (rx, Y + 272, 288, H - 272 - M, d);
	Fl_Light_Button *g = new Fl_Light_Button (rx + 305, Y + M, 80, 26, tr ("Grid"));
	g->value (1);
	g->clear_visible_focus ();
	g->callback ([] (Fl_Widget *w, void *p) { Impl *d = impl (w, p); d->grid = ((Fl_Light_Button *) w)->value (); d->canvas->redraw (); }, d);
	r->resizable (d->preview);
	r->end ();

	end ();
	resizable (m);
	d->refresh ();
}

GfxEditor::~GfxEditor () { clear (); delete d; }

// --- Files -------------------------------------------------------------------

static const char *FILES [] = {"/gfx/tiles.txt", "/gfx/sprites.txt"};

bool GfxEditor::open (const std::string &folder, std::string &err) {
	Doc n [2];
	for (int i = 0; i < 2; i ++) {
		std::string f = folder + FILES [i];
		if (!n [i].file.load (f, err)) { err = f + ": " + err; return false; }
		n [i].saved = n [i].file.text ();
	}
	for (int i = 0; i < 2; i ++) d->docs [i] = n [i];
	d->folder = folder;
	d->readConfig ();
	d->scroll->scroll_to (0, 0);
	d->refresh ();
	return true;
}

bool GfxEditor::isOpen () const { return !d->folder.empty (); }
const std::string &GfxEditor::folder () const { return d->folder; }
bool GfxEditor::dirty () const { return isOpen () && (d->docs [0].dirty () || d->docs [1].dirty ()); }

bool GfxEditor::save (std::string &err) {
	for (auto &dc : d->docs) {
		if (!dc.dirty ()) continue;
		if (!dc.file.save (err)) { err = dc.file.path () + ": " + err; return false; }
		dc.saved = dc.file.text ();
	}
	if (onChange) onChange ();
	return true;
}

bool GfxEditor::conflict () const {
	for (auto &dc : d->docs) if (isOpen () && dc.dirty () && readAll (dc.file.path ()) != dc.saved) return true;
	return false;
}

void GfxEditor::checkOutside () {
	if (!isOpen ()) return;
	bool any = false;
	for (auto &dc : d->docs) {
		std::string t = readAll (dc.file.path ()), err;
		if (dc.dirty () || t == dc.saved || t.empty ()) continue;
		GfxFile f;
		if (!f.load (dc.file.path (), err)) continue;
		dc.before ();
		dc.file = f;
		dc.saved = f.text ();
		any = true;
	}
	d->readConfig ();
	d->refresh ();
	if (any) d->status (tr ("The files have changed outside, and have been read again"));
}

// --- Editing -----------------------------------------------------------------

void GfxEditor::sheet (int which) { d->which = which; d->select (d->doc ().sel); }
int GfxEditor::sheet () const { return d->which; }
void GfxEditor::tool (Tool t) { d->tool = t; d->refresh (); }
void GfxEditor::colour (int c) { d->colour = c; d->tool = PAINT; d->refresh (); }

void GfxEditor::undo () {
	Doc &dc = d->doc ();
	if (dc.undos.empty ()) return;
	dc.redos.push_back (dc.file.cells);
	dc.file.cells = dc.undos.back ();
	dc.undos.pop_back ();
	d->refresh ();
}

void GfxEditor::redo () {
	Doc &dc = d->doc ();
	if (dc.redos.empty ()) return;
	dc.undos.push_back (dc.file.cells);
	dc.file.cells = dc.redos.back ();
	dc.redos.pop_back ();
	d->refresh ();
}

void GfxEditor::copy () {
	if (Cell *c = d->cell ()) { d->clip = *c; d->hasClip = true; d->status (tr ("Copied")); }
}

void GfxEditor::paste () {
	if (!d->hasClip || !d->cell ()) return;
	d->doc ().before ();
	*d->cell () = d->clip;
	d->doc ().unneeded ();
	d->refresh ();
}

void GfxEditor::addCell () {
	Doc &dc = d->doc ();
	if (!isOpen ()) return;
	if (dc.file.cells.size () >= (d->which == TILES ? 256 : 64)) { d->status (tr ("There are no more")); return; }
	dc.before ();
	dc.file.cells.push_back (filled (0x80));
	d->select ((int) dc.file.cells.size () - 1);
}

void GfxEditor::removeLast () {
	Doc &dc = d->doc ();
	size_t least = d->which == TILES ? 19 : 17;		// Those the engine needs
	if (!isOpen ()) return;
	if (dc.file.cells.size () <= least) { d->status (tr ("The engine needs the first ") + std::to_string (least)); return; }
	dc.before ();
	dc.file.cells.pop_back ();
	d->select (std::min (dc.sel, (int) dc.file.cells.size () - 1));
}

void GfxEditor::apply (Op op) {
	Cell *c = d->cell ();
	if (!c) return;
	int stay = 0;
	d->doc ().before ();
	switch (op) {
		case FLIP_H: stay = flipHorizontal (*c); break;
		case FLIP_V: stay = flipVertical (*c); break;
		case INVERT: invert (*c); break;
		case LEFT: shift (*c, -1, 0); break;
		case RIGHT: shift (*c, 1, 0); break;
		case UP: shift (*c, 0, -1); break;
		case DOWN: shift (*c, 0, 1); break;
		case CLEAR: *c = filled (0x80); break;
	}
	d->doc ().unneeded ();
	d->refresh ();
	if (stay) d->status (std::to_string (stay) + (stay == 1 ? tr (" character has") : tr (" characters have")) + tr (" no mirror image: moved, but not flipped"));
}

// --- PNG ---------------------------------------------------------------------

const std::vector<Cell> &GfxEditor::cells (int which) const { return d->docs [which].file.cells; }

bool GfxEditor::exportPng (const std::string &file, std::string &err) { return exportPng (sheet (), file, err); }

bool GfxEditor::exportPng (int which, const std::string &file, std::string &err) {
	const auto &cells = this->cells (which);
	Pixels p (256, ((int) cells.size () + 7) / 8 * 32);
	std::fill (p.v.begin (), p.v.end (), 0);
	for (size_t i = 0; i < cells.size (); i ++) p.cell (cells [i], (int) i % 8 * 32, (int) i / 8 * 32, 1);
	if (fl_write_png (file.c_str (), p.v.data (), p.w, p.h, 1)) { err = tr ("can't write it"); return false; }
	return true;
}

bool GfxEditor::importPng (const std::string &file, std::string &err) {
	Fl_PNG_Image img (file.c_str ());
	if (img.fail () || !img.d ()) { err = tr ("it is not a PNG"); return false; }
	int w = img.data_w (), h = img.data_h (), n = img.d ();
	if (w % 32 || h % 32) { err = tr ("width and height should be multiples of 32"); return false; }

	const uint8_t *px = (const uint8_t *) img.data () [0];
	int ld = img.ld () ? img.ld () : w * n;
	std::vector<Cell> cells;
	int bad = 0;
	std::string where;
	for (int cy = 0; cy < h; cy += 32) for (int cx = 0; cx < w; cx += 32) {
		Cell c;
		for (int i = 0; i < 16; i ++) {
			uint8_t rows [8] = {0};
			int x0 = cx + (i & 3) * 8, y0 = cy + (i >> 2) * 8;
			for (int y = 0; y < 8; y ++) for (int x = 0; x < 8; x ++) {
				const uint8_t *q = px + (y0 + y) * ld + (x0 + x) * n;
				int v = n < 3 ? q [0] * 3 : q [0] + q [1] + q [2];
				if (v < 384) rows [y] |= 0x80 >> x;
			}
			int code = charFromPixels (rows);
			if (code < 0 && !bad ++) where = tr ("cell ") + std::to_string (cells.size ()) + tr (", character ") + std::to_string (i & 3) + ", " + std::to_string (i >> 2);
			c [i] = code < 0 ? 0x80 : (uint8_t) code;
		}
		cells.push_back (c);
	}
	if (bad) { err = std::to_string (bad) + tr (" squares of 8x8 are not characters of the ZX81. The first one: ") + where; return false; }

	// If the picture has black cells left at the end, they are not cells
	Doc &dc = d->doc ();
	while (cells.size () > dc.file.cells.size () && cells.back () == filled (0x80)) cells.pop_back ();
	for (size_t i = cells.size (); i < dc.file.cells.size (); i ++) cells.push_back (dc.file.cells [i]);
	dc.before ();
	dc.file.cells = cells;
	dc.unneeded ();
	d->refresh ();
	return true;
}
