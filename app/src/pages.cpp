// pages.cpp - See pages.h
// Copyleft 2026 The Mojon Twins

#include "pages.h"
#include "files.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Int_Input.H>
#include <FL/Fl_Toggle_Button.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <cmath>
#include <cstdlib>

static const int M = 14;

static Fl_Box *heading (int x, int y, int w, const char *t = "") {
	Fl_Box *b = new Fl_Box (x, y, w, 26, t);
	b->labelfont (FL_HELVETICA_BOLD);
	b->labelsize (18);
	b->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	return b;
}

// A cell, px pixels wide, to an image of greys
static void paintCell (std::vector<uint8_t> &img, int w, int x, int y, const Cell &c, int px) {
	auto to = [px] (int i) { return std::max (i * 32 / px + 1, (i + 1) * 32 / px); };
	for (int j = 0; j < px; j ++) for (int i = 0; i < px; i ++) {
		int black = 0, n = 0;
		for (int v = j * 32 / px; v < to (j); v ++) for (int u = i * 32 / px; u < to (i); u ++, n ++) black += charPixel (c [v / 8 * 4 + u / 8], u & 7, v & 7);
		img [(y + j) * w + x + i] = (uint8_t) (255 - 255 * black / n);
	}
}

// --- Settings --------------------------------------------------------------------

SettingsPage::SettingsPage (int X, int Y, int W, int H) : Fl_Group (X, Y, W, H) {
	title = heading (X + M, Y + 10, W - 2 * M);
	scroll = new Fl_Scroll (X + M, Y + 44, W - 2 * M, H - 44 - 8);
	scroll->type (Fl_Scroll::VERTICAL);
	scroll->end ();
	end ();
	resizable (scroll);
}

void SettingsPage::set (Config *c, int p, bool open) {
	bool same = c == cfg && p == page;
	int pos = same ? scroll->yposition () : 0;
	cfg = c; page = p; mapOpen = open;
	fill ();
	if (pos) scroll->scroll_to (0, pos);
}

void SettingsPage::again (void *p) { ((SettingsPage *) p)->fill (); }

void SettingsPage::resize (int x, int y, int w, int h) {
	bool other = w != this->w ();
	Fl_Group::resize (x, y, w, h);
	// The comments have to be broken again
	if (other && cfg) { Fl::remove_timeout (again, this); Fl::add_timeout (0.1, again, this); }
}

static bool isNumber (const std::string &s) {
	if (s.empty ()) return false;
	char *e;
	strtol (s.c_str (), &e, 0);
	return !*e;
}

void SettingsPage::fill () {
	if (!cfg || page >= (int) cfg->pages.size ()) return;
	const int NAME = 250, VALUE = 190;
	scroll->scroll_to (0, 0);
	scroll->clear ();
	scroll->begin ();
	const Config::Page &pg = cfg->pages [page];
	title->copy_label ((pg.section.empty () ? pg.title : pg.section + ": " + pg.title).c_str ());
	int x = scroll->x (), y = scroll->y () + 4, w = scroll->w () - 24;
	auto text = [&] (const std::string &t, int tx, int tw, Fl_Color c) {
		std::string s;
		for (char k : t) { s += k; if (k == '@') s += k; }		// @ is special in labels
		int ww = tw, hh = 0;
		fl_font (FL_HELVETICA, 13);
		fl_measure (s.c_str (), ww, hh, 0);
		hh = std::max (24, hh + 6);
		Fl_Box *b = new Fl_Box (tx, y, tw, hh);
		b->copy_label (s.c_str ());
		b->labelsize (13);
		b->labelcolor (c);
		b->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_WRAP);
		return hh;
	};
	struct Row : public Fl_Callback_User_Data {
		SettingsPage *p; int item; bool number;
		Fl_Check_Button *on = nullptr;
		Fl_Input *value = nullptr;
		Row (SettingsPage *p, int i, bool n) : p (p), item (i), number (n) {}
	};
	auto changed = [] (Fl_Widget *w, void *v) {
		Row *r = (Row *) v;
		bool on = !r->on || r->on->value ();
		if (r->value) {
			if (on) r->value->activate (); else r->value->deactivate ();
			r->value->textcolor (r->number && !isNumber (r->value->value ()) ? FL_RED : FL_FOREGROUND_COLOR);
			r->value->redraw ();
			if (w == r->on && on) r->value->take_focus ();
		}
		// A half written number is not a number yet
		if (r->value && r->number && !isNumber (r->value->value ())) return;
		r->p->cfg->set (r->item, on, r->value ? r->value->value () : "");
		if (r->p->onChange) r->p->onChange ();
	};
	for (int k : cfg->pages [page].items) {
		const auto &i = cfg->items [k];
		if (!i.hint.empty ()) y += 6 + text (i.hint, x, w, fl_rgb_color (90, 90, 90));
		bool size = mapOpen && (i.name == "MAP_W" || i.name == "MAP_H" || i.name == "ROOM_H");
		Row *r = new Row (this, k, isNumber (i.value));
		if (i.optional) {
			r->on = new Fl_Check_Button (x, y, NAME, 24);
			r->on->copy_label (i.name.c_str ());
			r->on->value (i.on);
			r->on->labelsize (13);
			r->on->callback (changed, r);
		} else {
			Fl_Box *b = new Fl_Box (x + 20, y, NAME - 20, 24);
			b->copy_label (i.name.c_str ());
			b->labelsize (13);
			b->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
		}
		if (i.hasValue) {
			r->value = new Fl_Input (x + NAME, y, isNumber (i.value) ? 70 : VALUE - 10, 24);
			r->value->value (i.value.c_str ());
			r->value->textsize (13);
			r->value->when (FL_WHEN_CHANGED);
			r->value->callback (changed, r);
			if (!i.on || size) r->value->deactivate ();
		}
		std::string c = i.comment;
		if (size) c += (c.empty () ? "" : ". ") + std::string ("Aportador is open: change it there, or close it first");
		y += 4 + (c.empty () ? 24 : text (c, x + NAME + VALUE, w - NAME - VALUE, FL_FOREGROUND_COLOR));
		(r->value ? (Fl_Widget *) r->value : r->on)->user_data (r, true);	// It goes with the widget
		if (r->value && r->on) r->on->user_data (r);
	}
	scroll->end ();
	scroll->redraw ();
}

// --- Behaviours ------------------------------------------------------------------

struct Kind { const char *name, *tip; int value; unsigned colour; };
static const Kind KINDS [] = {
	{"Nothing", "The player goes over it. 0", 0, 0xb0b0b000}, {"Kills", "The player goes over it, and is hurt. 1", 1, 0xc0392b00},
	{"Hides", "The player goes over it, and fanties don't see him. 2", 2, 0x8a5fb000}, {"Platform", "It only stops the player when he falls on it. 4", 4, 0x2f7fb800},
	{"Solid", "It stops the player from all sides. 8", 8, 0x40404000}, {"Pick-up", "The player gets it by touching it, with ENABLE_PICKUPS. 64", 64, 0x3a8f4a00}, {"Other", "Any number, for your own code", -1, 0xb8860b00}};

struct BehavioursPage::View : public Fl_Widget {
	static const int CW = 84, CH = 108;
	Config *cfg = nullptr;
	std::vector<Cell> tiles;
	int value = 8, over = -1;
	BehavioursPage *page = nullptr;

	View (int x, int y, int w, int h) : Fl_Widget (x, y, w, h) {}
	int count () const { return cfg ? std::min (tiles.size (), cfg->behaviours.size ()) : 0; }
	int cols () const { return std::max (1, w () / CW); }
	int at () const {
		int c = (Fl::event_x () - x ()) / CW, n = (Fl::event_y () - y ()) / CH * cols () + c;
		return Fl::event_inside (this) && c < cols () && n >= 0 && n < count () ? n : -1;
	}
	void draw () override {
		fl_rectf (x (), y (), w (), h (), FL_BACKGROUND_COLOR);
		std::vector<uint8_t> img (64 * 64);
		for (int n = 0; n < count (); n ++) {
			int px = x () + n % cols () * CW + 8, py = y () + n / cols () * CH + 4;
			paintCell (img, 64, 0, 0, tiles [n], 64);
			fl_draw_image_mono (img.data (), px + 2, py + 2, 64, 64);
			int v = cfg->behaviours [n];
			const Kind *k = &KINDS [6];
			for (auto &q : KINDS) if (q.value == v) k = &q;
			fl_color (k->colour);
			fl_rectf (px, py + 68, 68, 18);
			fl_line_style (FL_SOLID, 2);
			fl_rect (px + 1, py + 1, 67, 67);
			fl_line_style (0);
			fl_color (v ? FL_WHITE : FL_BLACK);
			fl_font (FL_HELVETICA, 12);
			std::string t = k->value < 0 ? std::to_string (v) : k->name;
			fl_draw (t.c_str (), px, py + 68, 68, 18, FL_ALIGN_CENTER);
			fl_color (FL_BLACK);
			fl_draw (std::to_string (n).c_str (), px, py + 86, 68, 14, FL_ALIGN_CENTER);
			if (n == over) { fl_color (FL_BLACK); fl_rect (px - 3, py - 3, 74, 106); }
		}
	}
	int handle (int e) override {
		int n = at ();
		switch (e) {
			case FL_ENTER: case FL_MOVE: if (n != over) { over = n; redraw (); } return 1;
			case FL_LEAVE: over = -1; redraw (); return 1;
			case FL_PUSH: case FL_DRAG:
				if (n < 0) return 1;
				if (Fl::event_button () == FL_RIGHT_MOUSE) { page->choose (cfg->behaviours [n]); return 1; }
				if (cfg->behaviours [n] != value) {
					cfg->setBehaviour (n, value);
					redraw ();
					if (page->onChange) page->onChange ();
				}
				return 1;
			case FL_RELEASE: return 1;
		}
		return 0;
	}
	void fit (int w) {
		size (w, h ());
		size (w, std::max (10, (count () + cols () - 1) / cols () * CH));
	}
	void resize (int X, int Y, int W, int H) override { Fl_Widget::resize (X, Y, W, cfg ? std::max (10, (count () + std::max (1, W / CW) - 1) / std::max (1, W / CW) * CH) : H); }
};

BehavioursPage::BehavioursPage (int X, int Y, int W, int H) : Fl_Group (X, Y, W, H) {
	heading (X + M, Y + 10, W - 2 * M, "Tile behaviours");
	Fl_Group *bar = new Fl_Group (X + M, Y + 46, W - 2 * M, 28);
	for (int i = 0; i < 7; i ++) {
		Fl_Button *b = kinds [i] = new Fl_Toggle_Button (X + M + i * 88, Y + 46, 84, 28, KINDS [i].name);
		b->type (FL_RADIO_BUTTON);
		b->tooltip (KINDS [i].tip);
		b->selection_color (KINDS [i].colour);
		b->clear_visible_focus ();
		b->callback ([] (Fl_Widget *w, void *p) {
			BehavioursPage *b = (BehavioursPage *) p;
			for (int i = 0; i < 7; i ++) if (w == b->kinds [i]) b->choose (i < 6 ? KINDS [i].value : atoi (b->other->value ()));
			if (w == b->kinds [6]) { b->kinds [6]->setonly (); b->other->take_focus (); }
		}, this);
	}
	other = new Fl_Int_Input (X + M + 7 * 88, Y + 46, 54, 28);
	other->value ("16");
	other->when (FL_WHEN_CHANGED);
	other->callback ([] (Fl_Widget *, void *p) {
		BehavioursPage *b = (BehavioursPage *) p;
		b->kinds [6]->setonly ();
		b->view->value = std::min (255, std::max (0, atoi (b->other->value ())));
	}, this);
	bar->resizable (nullptr);
	bar->end ();
	Fl_Box *t = new Fl_Box (X + M, Y + 78, W - 2 * M, 22, "Choose one and click on the tiles. The right button takes the one of a tile. The box (14) and the lock (15) have to be solid.");
	t->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	t->labelsize (13);
	scroll = new Fl_Scroll (X + M, Y + 108, W - 2 * M, H - 108 - 8);
	scroll->type (Fl_Scroll::VERTICAL);
	view = new View (X + M, Y + 108, W - 2 * M - 20, 100);
	view->page = this;
	scroll->end ();
	end ();
	resizable (scroll);
	choose (8);
}

void BehavioursPage::choose (int v) {
	view->value = v;
	int k = 6;
	for (int i = 0; i < 6; i ++) if (KINDS [i].value == v) k = i;
	kinds [k]->setonly ();
	if (k == 6) other->value (std::to_string (v).c_str ());
	for (int i = 0; i < 7; i ++) kinds [i]->labelcolor (i == k && i ? FL_WHITE : FL_BLACK);
	redraw ();
}

void BehavioursPage::set (Config *c, const std::vector<Cell> &tiles) {
	view->cfg = c;
	view->tiles = tiles;
	view->fit (scroll->w () - 20);
	scroll->redraw ();
}

// --- Map -------------------------------------------------------------------------

struct MapPage::View : public Fl_Widget {
	const Map *map = nullptr;
	const Config *cfg = nullptr;
	std::vector<Cell> tiles;
	std::string error;
	MapPage *page = nullptr;
	View (int x, int y, int w, int h) : Fl_Widget (x, y, w, h) {}

	void draw () override {
		fl_push_clip (x (), y (), w (), h ());
		fl_rectf (x (), y (), w (), h (), fl_rgb_color (120, 120, 120));
		if (!error.empty ()) {
			fl_color (FL_WHITE);
			fl_font (FL_HELVETICA, 14);
			fl_draw (error.c_str (), x () + 20, y () + 20, w () - 40, h () - 40, FL_ALIGN_CENTER | FL_ALIGN_WRAP);
		} else if (map && map->w) drawMap ();
		fl_pop_clip ();
	}
	void drawMap () {
		const int GAP = 3, RW = 8, tw = map->w * RW, th = map->h * map->roomH;
		int px = 32;
		while (px > 2 && (tw * px + (map->w - 1) * GAP > w () - 16 || th * px + (map->h - 1) * GAP > h () - 16)) px --;
		int rw = RW * px, rh = map->roomH * px;
		int ox = x () + std::max (8, (w () - map->w * (rw + GAP)) / 2), oy = y () + std::max (8, (h () - map->h * (rh + GAP)) / 2);
		std::vector<uint8_t> img (rw * rh);
		auto cell = [&] (int n, int cx, int cy) {
			if (n >= 0 && n < (int) tiles.size ()) paintCell (img, rw, cx * px, cy * px, tiles [n], px);
			else for (int j = 0; j < px; j ++) for (int i = 0; i < px; i ++) img [(cy * px + j) * rw + cx * px + i] = (i ^ j) & 2 ? 90 : 160;
		};
		for (int ry = 0; ry < map->h; ry ++) for (int rx = 0; rx < map->w; rx ++) {
			int n = ry * map->w + rx, bx = ox + rx * (rw + GAP), by = oy + ry * (rh + GAP);
			for (int j = 0; j < map->roomH; j ++) for (int i = 0; i < RW; i ++) cell (map->tile (rx * RW + i, ry * map->roomH + j), i, j);
			Map::Hotspot hs = map->hotspot (n);
			bool in = hs.type && hs.x >= 0 && hs.x < RW && hs.y >= 0 && hs.y < map->roomH;
			if (in) cell (hs.type == 3 ? 16 : 16 + hs.type, hs.x, hs.y);
			fl_draw_image_mono (img.data (), bx, by, rw, rh);
			auto mx = [&] (int c) { return bx + c * px + px / 2; };
			auto my = [&] (int c) { return by + c * px + px / 2; };
			if (in) { fl_color (fl_rgb_color (30, 140, 60)); fl_line_style (FL_SOLID, 2); fl_rect (bx + hs.x * px, by + hs.y * px, px, px); }
			for (auto &e : map->enemies (n)) {
				int r = std::max (3, px / 3);
				fl_color (e.type == 4 ? fl_rgb_color (30, 90, 200) : fl_rgb_color (200, 30, 30));
				fl_line_style (FL_SOLID, 2);
				bool moves = e.speed > 0 && (e.x1 != e.x2 || e.y1 != e.y2);
				if (moves) fl_line (mx (e.x1), my (e.y1), mx (e.x2), my (e.y2));
				fl_pie (mx (e.x1) - r, my (e.y1) - r, 2 * r, 2 * r, 0, 360);
				if (moves) fl_rect (mx (e.x2) - r / 2 - 1, my (e.y2) - r / 2 - 1, r + 2, r + 2);
				if (px >= 16) {
					fl_color (FL_WHITE);
					fl_font (FL_HELVETICA_BOLD, px / 2);
					fl_draw (std::to_string (e.type).c_str (), mx (e.x1) - r, my (e.y1) - r, 2 * r, 2 * r, FL_ALIGN_CENTER);
				}
			}
			fl_line_style (0);
			if (n == cfg->number ("SCR_INICIO", -1)) {
				// A player is as big as a tile
				int sx = bx + cfg->number ("PLAYER_INI_X") * px, sy = by + cfg->number ("PLAYER_INI_Y") * px;
				fl_rectf (sx, sy, px, px, fl_rgb_color (255, 210, 0));
				fl_color (FL_BLACK);
				fl_font (FL_HELVETICA_BOLD, std::max (6, px - 2));
				fl_draw ("P", sx, sy, px, px, FL_ALIGN_CENTER);
			}
			if (px >= 5) {
				std::string t = std::to_string (n);
				fl_font (FL_HELVETICA, 11);
				int tw = (int) fl_width (t.c_str ()) + 6;
				fl_rectf (bx, by, tw, 13, fl_rgb_color (255, 255, 200));
				fl_color (FL_BLACK);
				fl_draw (t.c_str (), bx, by, tw, 13, FL_ALIGN_CENTER);
			}
		}
	}
	int handle (int e) override {
		if (e == FL_PUSH) return 1;
		if (e == FL_RELEASE && Fl::event_clicks () && page->edit [0]->active ()) { Fl::event_clicks (0); page->onEdit (false); return 1; }
		return 0;
	}
};

MapPage::MapPage (int X, int Y, int W, int H) : Fl_Group (X, Y, W, H) {
	heading (X + M, Y + 10, W - 2 * M, "Map and enemies");
	Fl_Group *bar = new Fl_Group (X + M, Y + 44, W - 2 * M, 28);
	static const char *names [] = {"Edit the map", "Enemies and objects"};
	for (int i = 0; i < 2; i ++) {
		edit [i] = new Fl_Button (X + M + i * 160, Y + 44, 154, 28, names [i]);
		edit [i]->clear_visible_focus ();
		edit [i]->callback ([] (Fl_Widget *w, void *p) { MapPage *m = (MapPage *) p; m->onEdit (w == m->edit [1]); }, this);
	}
	text = new Fl_Box (X + M + 326, Y + 44, W - 2 * M - 326, 28);
	text->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	text->labelsize (13);
	bar->resizable (text);
	bar->end ();
	view = new View (X + M, Y + 82, W - 2 * M, H - 82 - 8);
	view->page = this;
	end ();
	resizable (view);
}

void MapPage::set (const Map *m, const Config *c, const std::vector<Cell> &tiles, const std::string &error, bool open) {
	view->map = m;
	view->cfg = c;
	view->tiles = tiles;
	view->error = error;
	std::string t = open ? "It is open in Aportador. What you save there is seen here" : "";
	if (!open && error.empty ()) {
		int e = 0, h = 0;
		for (int i = 0; i < m->w * m->h; i ++) { e += (int) m->enemies (i).size (); h += m->hotspot (i).type != 0; }
		t = std::to_string (m->w) + " x " + std::to_string (m->h) + " rooms, " + std::to_string (m->roomH) + " tiles high. Enemies and platforms: " + std::to_string (e) + ". Objects, keys and refills: " + std::to_string (h) + ". P is the player";
	}
	text->copy_label (t.c_str ());
	for (auto b : edit) if (open || !error.empty ()) b->deactivate (); else b->activate ();
	redraw ();
}

// --- Memory ----------------------------------------------------------------------

void MemoryBar::draw () {
	int H = legend ? 26 : h (), W = w () - 2;
	fl_rectf (x (), y (), w (), h (), FL_BACKGROUND_COLOR);
	fl_rectf (x (), y (), w (), H, FL_WHITE);
	fl_font (FL_HELVETICA, legend ? 13 : 12);
	int used = 0, total = std::max (16384, 16384 - memory.free);
	if (memory.known) for (auto &p : memory.parts) {
		int a = (int) ((long long) used * W / total), b = (int) ((long long) (used + p.size) * W / total);
		fl_rectf (x () + 1 + a, y () + 1, b - a, H - 2, p.colour);
		used += p.size;
	}
	std::string f = !memory.known ? "Not built yet" : memory.free < 0 ? std::to_string (-memory.free) + " bytes too many" : std::to_string (memory.free) + " bytes free";
	fl_color (memory.known && memory.free < 0 ? fl_rgb_color (200, 0, 0) : fl_rgb_color (90, 90, 90));
	fl_rect (x (), y (), w (), H);
	// In the free part, if there is room for it, and in any case readable
	int tw = (int) fl_width (f.c_str ()) + 10, tx = x () + w () - tw - 1;
	if (memory.known) fl_rectf (tx, y () + 1, tw, H - 2, memory.free < 0 ? fl_rgb_color (200, 0, 0) : FL_WHITE);
	fl_color (memory.known && memory.free < 0 ? FL_WHITE : FL_BLACK);
	fl_draw (f.c_str (), tx, y (), tw, H, FL_ALIGN_CENTER);
	if (!legend || !memory.known) return;
	int col = w () / 4;
	for (size_t i = 0; i < memory.parts.size (); i ++) {
		auto &p = memory.parts [i];
		int px = x () + (int) i % 4 * col, py = y () + 34 + (int) i / 4 * 22;
		fl_rectf (px, py + 3, 12, 12, p.colour);
		fl_color (FL_BLACK);
		fl_draw ((p.name + ": " + std::to_string (p.size)).c_str (), px + 18, py, col - 18, 18, FL_ALIGN_LEFT);
	}
}

int MemoryBar::handle (int e) {
	if (e == FL_PUSH) return 1;
	if (e == FL_RELEASE) { do_callback (); return 1; }
	return Fl_Widget::handle (e);
}

// --- Code ------------------------------------------------------------------------

template <class B> void Code<B>::draw () {
	// FLTK finds the tab stops with int (x / tab): if a tab is not a whole number
	// of pixels, x can be a hair before the stop, and the next tab adds nothing.
	// So letters are a number of quarters of a pixel wide. As in Churrera
	this->mColumnScale = 0;
	this->x_to_col (0);
	if (this->mColumnScale < 1) this->mColumnScale = this->textsize () * 0.6;
	this->mColumnScale = std::floor (this->mColumnScale * 4 + 0.5) / 4;
	B::draw ();
	#ifdef _WIN32
		// The space under the letters is rounded down, and the underscore of
		// Courier New is just there: the line below covers it. Here it is again
		Fl_Text_Buffer *b = this->mBuffer;
		if (!b || !this->mLineStarts) return;
		auto &a = this->text_area;
		int cw = (int) std::ceil (this->mColumnScale);
		fl_push_clip (a.x, a.y, a.w, a.h);
		for (int l = 0; l < this->mNVisibleLines; l ++) {
			int p = this->mLineStarts [l], x, y;
			if (p < 0) break;
			for (int e = b->line_end (p); p < e; p = b->next_char (p)) {
				if (b->byte_at (p) != '_' || !this->position_to_xy (p, &x, &y)) continue;
				fl_color (b->primary_selection ()->includes (p) ? fl_contrast (this->textcolor (), Fl::focus () == this ? this->selection_color () : fl_color_average (this->color (), this->selection_color (), 0.4f)) : this->textcolor ());
				fl_rectf (x, y + this->mMaxsize - 1, cw, 1);
			}
		}
		fl_pop_clip ();
	#endif
}

// --- Build -----------------------------------------------------------------------

BuildPage::BuildPage (int X, int Y, int W, int H) : Fl_Group (X, Y, W, H) {
	heading (X + M, Y + 10, W - 2 * M, "Build and memory");
	Fl_Group *g = new Fl_Group (X + M, Y + 44, W - 2 * M, 28);
	static const char *names [] = {"Build", "Build and run", "Run", "Stop"};
	for (int i = 0; i < 4; i ++) {
		buttons [i] = new Fl_Button (X + M + i * 124, Y + 44, 118, 28, names [i]);
		buttons [i]->clear_visible_focus ();
		buttons [i]->callback ([] (Fl_Widget *w, void *p) { BuildPage *b = (BuildPage *) p; for (int i = 0; i < 4; i ++) if (w == b->buttons [i]) b->onButton (i); }, this);
	}
	g->resizable (nullptr);
	g->end ();
	bar = new MemoryBar (X + M, Y + 84, W - 2 * M, 80);
	bar->legend = true;
	out = new Code<Fl_Text_Display> (X + M, Y + 172, W - 2 * M, H - 172 - 8);
	out->buffer (new Fl_Text_Buffer);
	out->textfont (FL_COURIER);
	out->textsize (13);
	out->cursor_style (Fl_Text_Display::SIMPLE_CURSOR);
	end ();
	resizable (out);
	busy (false);
}

void BuildPage::clear () { out->buffer ()->text (""); }

void BuildPage::add (const std::string &t) {
	out->buffer ()->append (t.c_str ());
	out->insert_position (out->buffer ()->length ());
	out->show_insert_position ();
}

void BuildPage::busy (bool b) {
	for (int i = 0; i < 4; i ++) if (b == (i == STOP)) buttons [i]->activate (); else buttons [i]->deactivate ();
}

// --- Text ------------------------------------------------------------------------

TextPage::TextPage (int X, int Y, int W, int H) : Fl_Group (X, Y, W, H) {
	title = heading (X + M, Y + 10, W - 2 * M);
	editor = new Code<Fl_Text_Editor> (X + M, Y + 44, W - 2 * M, H - 44 - 8);
	editor->textfont (FL_COURIER);
	editor->textsize (14);
	editor->linenumber_width (46);
	editor->linenumber_size (12);
	editor->linenumber_fgcolor (fl_rgb_color (130, 130, 130));
	end ();
	resizable (editor);
}

TextPage::~TextPage () { editor->buffer (nullptr); }

void TextPage::closeAll () {
	now = nullptr;
	editor->buffer (nullptr);
	docs.clear ();
}

static std::string withoutCr (const std::string &t) {
	std::string o;
	for (char c : t) if (c != '\r') o += c;
	return o;
}

void TextPage::modified (int, int ins, int del, int, const char *, void *p) {
	Doc *d = (Doc *) p;
	if ((ins || del) && d->page->onChange) d->page->onChange ();
}

static void setText (Fl_Text_Buffer &b, const std::string &t) {
	b.canUndo (0);				// Undo does not go before this
	b.text (t.c_str ());
	b.canUndo (1);
}

bool TextPage::open (const std::string &file, std::string &err) {
	Doc *d = nullptr;
	for (auto &q : docs) if (q->file == file) d = q.get ();
	if (!d) {
		std::string t;
		if (!readFile (file, t)) { err = "can't open " + file; return false; }
		docs.emplace_back (new Doc);
		d = docs.back ().get ();
		d->file = file;
		d->page = this;
		d->crlf = t.find ("\r\n") != std::string::npos;
		d->saved = withoutCr (t);
		d->buffer.tab_distance (4);
		setText (d->buffer, d->saved);
		d->buffer.add_modify_callback (modified, d);
	}
	if (now != d) {
		if (now) { now->cursor = editor->insert_position (); now->top = editor->scroll_row (); }
		now = d;
		editor->buffer (&d->buffer);
		editor->insert_position (d->cursor);
		editor->scroll (d->top, 0);
	}
	title->copy_label (file.substr (file.rfind ('/') + 1).c_str ());
	return true;
}

static std::string textOf (const Fl_Text_Buffer &b) {
	char *p = b.text ();
	std::string s = p;
	free (p);
	return s;
}

bool TextPage::dirty () const {
	for (auto &d : docs) if (textOf (d->buffer) != d->saved) return true;
	return false;
}

bool TextPage::conflict () const {
	std::string t;
	for (auto &d : docs) if (textOf (d->buffer) != d->saved && readFile (d->file, t) && withoutCr (t) != d->saved) return true;
	return false;
}

bool TextPage::save (std::string &err) {
	for (auto &d : docs) {
		std::string t = textOf (d->buffer), o;
		if (t == d->saved) continue;
		for (char c : t) { if (c == '\n' && d->crlf) o += '\r'; o += c; }
		if (!writeFile (d->file, o, err)) { err = d->file + ": " + err; return false; }
		d->saved = t;
	}
	return true;
}

void TextPage::checkOutside () {
	for (auto &d : docs) {
		std::string t;
		if (textOf (d->buffer) != d->saved || !readFile (d->file, t) || (t = withoutCr (t)) == d->saved) continue;
		d->saved = t;
		setText (d->buffer, t);
	}
}
