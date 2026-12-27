// screeneditor.cpp - See screeneditor.h
// Copyleft 2026 The Mojon Twins

#include "screeneditor.h"
#include "files.h"
#include "i18n.h"
#include "look.h"

#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Light_Button.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/Fl_Toggle_Button.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <cstdlib>
#include <vector>

static const Fl_Color MARK = 0xFF8C0000, GRID = 0x4A90D900;
static const int W = ScreenFile::W, H = ScreenFile::H;
static const char *FILES [] = {"/gfx/title.txt", "/gfx/ending.txt"};

typedef std::array<uint8_t, W * H> Cells;

static void character (std::vector<uint8_t> &v, int line, int code, int x, int y, int scale) {
	for (int j = 0; j < 8 * scale; j ++) for (int i = 0; i < 8 * scale; i ++)
		v [(y + j) * line + x + i] = charPixel (code, i / scale, j / scale) ? 0 : 255;
}

struct Rect {
	int x = 0, y = 0, w = 0, h = 0;
	bool has (int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

struct ScreenDoc {
	ScreenFile file;
	std::string saved, error;
	std::vector<Cells> undos, redos;
	bool dirty () const { return error.empty () && file.text () != saved; }
	void before () {
		undos.push_back (file.cells);
		if (undos.size () > 500) undos.erase (undos.begin ());
		redos.clear ();
	}
	void unneeded () { if (!undos.empty () && undos.back () == file.cells) undos.pop_back (); }
};

class ScreenCanvas;
class ScreenPalette;

struct ScreenEditor::Impl {
	ScreenEditor *ed = nullptr;
	std::string folder;
	ScreenDoc docs [2];
	int which = TITLE;
	Tool tool = CHARACTERS;
	int code = 0x80, col = BLACK;
	bool grid = true;
	Rect sel;								// w = 0: nothing
	int tx = 0, ty = 0, margin = 0;			// The cursor of the text
	std::vector<uint8_t> clip;
	int clipW = 0, clipH = 0;
	bool stamp = false;						// Pasting

	ScreenCanvas *canvas = nullptr;
	ScreenPalette *palette = nullptr;
	Fl_Button *tools [5], *colours [3];
	Fl_Check_Button *inverse = nullptr;
	Fl_Box *name = nullptr, *help = nullptr;

	ScreenDoc &doc () { return docs [which]; }
	uint8_t &at (int x, int y) { return doc ().file.cells [y * W + x]; }
	void status (const std::string &s) { if (ed->onStatus) ed->onStatus (s); }
	void refresh ();
	void fill (int x, int y, int code);
	bool key ();
};

// --- The screen ------------------------------------------------------------------

class ScreenCanvas : public Fl_Widget {
	ScreenEditor::Impl *d;
	int hx = -1, hy = -1;					// Dot under the mouse: 64x48
	int button = 0, sx = 0, sy = 0;

	int zoom () const { return std::max (1, std::min (w () / (W * 8), h () / (H * 8))); }
	int left () const { return x () + (w () - zoom () * W * 8) / 2; }
	int top () const { return y () + (h () - zoom () * H * 8) / 2; }

	bool dotAt (int &dx, int &dy) const {
		int s = zoom () * 4, px = Fl::event_x (), py = Fl::event_y ();
		dx = px < left () ? -1 : (px - left ()) / s;
		dy = py < top () ? -1 : (py - top ()) / s;
		return dx >= 0 && dy >= 0 && dx < W * 2 && dy < H * 2;
	}

	int result (int dx, int dy, int b) const {
		int now = d->at (dx / 2, dy / 2);
		if (d->tool != ScreenEditor::PAINT) return d->code;
		int c = d->col;
		if (b == FL_RIGHT_MOUSE) c = c == WHITE ? BLACK : WHITE;
		return paintDot (now, (dy & 1) * 2 + (dx & 1), c);
	}

	void paint (int dx, int dy) {
		if (dx < 0 || dy < 0 || dx >= W * 2 || dy >= H * 2) return;
		int r = result (dx, dy, button);
		if (goodCode (r)) d->at (dx / 2, dy / 2) = (uint8_t) r;
	}

	void pick (int dx, int dy) {
		int c = d->at (dx / 2, dy / 2), a [4];
		if (d->tool == ScreenEditor::PAINT && charToDots (c, a)) { d->ed->colour (a [(dy & 1) * 2 + (dx & 1)]); return; }
		d->code = c;
		if (d->tool != ScreenEditor::FILL) d->tool = ScreenEditor::CHARACTERS;
		d->refresh ();
	}

	void tell () {
		if (hx < 0) { d->status (""); return; }
		char h [8];
		snprintf (h, sizeof h, "%02X", d->at (hx / 2, hy / 2));
		d->status (std::to_string (hx / 2) + ", " + std::to_string (hy / 2) + ": " + h);
	}

	void putStamp () {
		for (int j = 0; j < d->clipH; j ++) for (int i = 0; i < d->clipW; i ++) {
			int x = hx / 2 + i, y = hy / 2 + j;
			if (x < W && y < H) d->at (x, y) = d->clip [j * d->clipW + i];
		}
	}

public:
	ScreenCanvas (int x, int y, int w, int h, ScreenEditor::Impl *d_) : Fl_Widget (x, y, w, h), d (d_) {}

	void draw () override {
		fl_rectf (x (), y (), w (), h (), FL_BACKGROUND_COLOR);
		if (!d->doc ().error.empty ()) {
			fl_color (errorColour ());
			fl_font (FL_HELVETICA, 14);
			fl_draw (d->doc ().error.c_str (), x () + 20, y (), w () - 40, h (), FL_ALIGN_CENTER | FL_ALIGN_WRAP);
			return;
		}
		int z = zoom (), k = z * 8, l = left (), t = top ();
		Cells show = d->doc ().file.cells;
		bool in = hx >= 0 && !button;
		if (in && d->stamp) for (int j = 0; j < d->clipH; j ++) for (int i = 0; i < d->clipW; i ++) if (hx / 2 + i < W && hy / 2 + j < H) show [(hy / 2 + j) * W + hx / 2 + i] = d->clip [j * d->clipW + i];
		if (in && !d->stamp && d->tool <= ScreenEditor::PAINT) show [hy / 2 * W + hx / 2] = (uint8_t) result (hx, hy, FL_LEFT_MOUSE);
		std::vector<uint8_t> v (W * k * H * k);
		for (int i = 0; i < W * H; i ++) character (v, W * k, show [i], i % W * k, i / W * k, z);
		fl_draw_image (v.data (), l, t, W * k, H * k, 1);
		if (d->grid) {
			fl_color (GRID);
			for (int i = 0; i <= W; i ++) fl_yxline (l + i * k, t, t + H * k);
			for (int i = 0; i <= H; i ++) fl_xyline (l, t + i * k, l + W * k);
		}
		auto box = [&] (int bx, int by, int bw, int bh) {
			fl_color (MARK);
			fl_line_style (FL_SOLID, 2);
			fl_rect (l + bx * k, t + by * k, bw * k + 1, bh * k + 1);
			fl_line_style (0);
		};
		if (d->sel.w && !d->stamp) box (d->sel.x, d->sel.y, d->sel.w, d->sel.h);
		if (d->tool == ScreenEditor::TEXT && !d->stamp) {
			box (d->tx, d->ty, 1, 1);
			fl_rectf (l + d->tx * k, t + d->ty * k + k - 3, k, 3, MARK);
		} else if (in && d->stamp) box (hx / 2, hy / 2, std::min (d->clipW, W - hx / 2), std::min (d->clipH, H - hy / 2));
		else if (in) box (hx / 2, hy / 2, 1, 1);
	}

	int handle (int e) override {
		int dx, dy;
		if (!d->doc ().error.empty ()) return Fl_Widget::handle (e);
		switch (e) {
			case FL_FOCUS: case FL_UNFOCUS: redraw (); return 1;
			case FL_KEYBOARD: return d->key ();
			case FL_ENTER:
			case FL_MOVE:
				if (!dotAt (dx, dy)) dx = dy = -1;
				if (dx != hx || dy != hy) { hx = dx; hy = dy; tell (); redraw (); }
				return 1;
			case FL_LEAVE: hx = hy = -1; d->status (""); redraw (); return 1;
			case FL_PUSH:
				take_focus ();
				if (!dotAt (dx, dy)) return 1;
				hx = dx; hy = dy;
				if (d->stamp) {
					if (Fl::event_button () == FL_LEFT_MOUSE) { d->doc ().before (); putStamp (); d->doc ().unneeded (); }
					else d->stamp = false;
					d->refresh ();
					return 1;
				}
				if (Fl::event_state (FL_ALT | FL_CTRL) || (Fl::event_button () != FL_LEFT_MOUSE && d->tool != ScreenEditor::PAINT)) { pick (dx, dy); return 1; }
				if (Fl::event_button () == FL_MIDDLE_MOUSE) return 1;
				sx = dx / 2; sy = dy / 2;
				if (d->tool == ScreenEditor::TEXT) {
					d->tx = d->margin = sx; d->ty = sy;
					d->inverse->value (d->at (sx, sy) >> 7);	// White on black, where it is black
					d->refresh ();
					return 1;
				}
				if (d->tool == ScreenEditor::FILL) {
					d->doc ().before ();
					d->fill (sx, sy, d->code);
					d->doc ().unneeded ();
					d->refresh ();
					return 1;
				}
				button = Fl::event_button ();
				if (d->tool == ScreenEditor::SELECT) d->sel = Rect ();
				else { d->doc ().before (); paint (dx, dy); }
				redraw ();
				return 1;
			case FL_DRAG: {
				if (!button) return 1;
				dotAt (dx, dy);
				if (d->tool == ScreenEditor::SELECT) {
					int ex = std::max (0, std::min (dx / 2, W - 1)), ey = std::max (0, std::min (dy / 2, H - 1));
					d->sel.x = std::min (sx, ex); d->sel.y = std::min (sy, ey);
					d->sel.w = abs (ex - sx) + 1; d->sel.h = abs (ey - sy) + 1;
					d->status (std::to_string (d->sel.w) + " x " + std::to_string (d->sel.h));
				} else {
					int n = std::max (abs (dx - hx), abs (dy - hy));
					for (int i = 1; i <= n; i ++) paint (hx + (dx - hx) * i / n, hy + (dy - hy) * i / n);
				}
				hx = dx; hy = dy;
				redraw ();
				return 1;
			}
			case FL_RELEASE:
				if (button) {
					button = 0;
					if (d->tool != ScreenEditor::SELECT) d->doc ().unneeded ();
					if (!dotAt (hx, hy)) hx = hy = -1;
					redraw ();
					if (d->ed->onChange) d->ed->onChange ();
				}
				return 1;
		}
		return Fl_Widget::handle (e);
	}
};

// A key, with the text tool
bool ScreenEditor::Impl::key () {
	int k = Fl::event_key ();
	if (k == FL_Escape) {
		if (stamp) stamp = false;
		else if (sel.w) sel = Rect ();
		else if (tool == TEXT) tool = CHARACTERS;
		else return false;
		refresh ();
		return true;
	}
	if (tool != TEXT || stamp || Fl::event_state (FL_CTRL | FL_META)) return false;
	uint8_t space = inverse->value () ? 0x80 : 0;
	auto put = [&] (uint8_t c) { doc ().before (); at (tx, ty) = c; doc ().unneeded (); };
	switch (k) {
		case FL_Left: tx = (tx + W - 1) % W; break;
		case FL_Right: tx = (tx + 1) % W; break;
		case FL_Up: ty = (ty + H - 1) % H; break;
		case FL_Down: ty = (ty + 1) % H; break;
		case FL_Home: tx = 0; break;
		case FL_End: tx = W - 1; break;
		case FL_Enter: case FL_KP_Enter: tx = margin; ty = (ty + 1) % H; break;
		case FL_BackSpace: if (tx) { tx --; put (space); } break;
		case FL_Delete: put (space); break;
		default: {
			int c = Fl::event_length () == 1 ? charFromAscii ((unsigned char) Fl::event_text () [0]) : -1;
			if (Fl::event_text () [0] == '\xC2' && Fl::event_text () [1] == '\xA3') c = 0x0C;		// The pound
			if (c < 0) { if (Fl::event_length ()) status (tr ("The ZX81 does not have that character")); return Fl::event_length () > 0; }
			put ((uint8_t) (c | space));
			if (tx < W - 1) tx ++;
		}
	}
	refresh ();
	return true;
}

void ScreenEditor::Impl::fill (int x, int y, int c) {
	int was = at (x, y);
	if (was == c) return;
	std::vector<std::pair<int, int>> todo {{x, y}};
	while (!todo.empty ()) {
		auto p = todo.back ();
		todo.pop_back ();
		if (p.first < 0 || p.second < 0 || p.first >= W || p.second >= H || at (p.first, p.second) != was) continue;
		at (p.first, p.second) = (uint8_t) c;
		for (int i = -1; i < 2; i += 2) { todo.push_back ({p.first + i, p.second}); todo.push_back ({p.first, p.second + i}); }
	}
}

// --- The 128 characters ------------------------------------------------------------

class ScreenPalette : public Fl_Widget {
	ScreenEditor::Impl *d;
public:
	ScreenPalette (int x, int y, ScreenEditor::Impl *d_) : Fl_Widget (x, y, 257, 129), d (d_) {}
	void draw () override {
		std::vector<uint8_t> v (256 * 128);
		for (int n = 0; n < 128; n ++) character (v, 256, n < 64 ? n : n + 64, n % 16 * 16, n / 16 * 16, 2);
		fl_draw_image (v.data (), x (), y (), 256, 128, 1);
		fl_color (GRID);
		for (int i = 0; i <= 16; i ++) fl_yxline (x () + i * 16, y (), y () + 128);
		for (int i = 0; i <= 8; i ++) fl_xyline (x (), y () + i * 16, x () + 256);
		int n = d->code < 64 ? d->code : d->code - 64;
		fl_color (MARK);
		fl_line_style (FL_SOLID, 3);
		fl_rect (x () + n % 16 * 16, y () + n / 16 * 16, 17, 17);
		fl_line_style (0);
	}
	int handle (int e) override {
		if (e != FL_PUSH && e != FL_DRAG) return Fl_Widget::handle (e);
		int c = (Fl::event_x () - x ()) / 16, r = (Fl::event_y () - y ()) / 16;
		if (Fl::event_x () < x () || Fl::event_y () < y () || c > 15 || r > 7) return 1;
		d->code = r * 16 + c + (r > 3 ? 64 : 0);
		if (d->tool != ScreenEditor::FILL) d->tool = ScreenEditor::CHARACTERS;
		d->refresh ();
		return 1;
	}
};

// --- Everything together -------------------------------------------------------------

void ScreenEditor::Impl::refresh () {
	static const char *helps [] = {
		"Left button: puts the character chosen above. Right button: takes the one there.",
		"Left button: paints dots. Right button: with the other colour. CTRL + click takes the colour.\n\nGrey paints two dots side by side, and the rest of the character has to be of one colour.",
		"Click where it starts, and type. ENTER goes to the next line, under the first letter. ESC when you finish.\n\nThere are only capital letters.",
		"Drag to select. Then the buttons below only change that, and CTRL + C copies it.\n\nCTRL + V pastes: it follows the mouse, a click puts it, and the right button ends. It can go to the other screen.",
		"Fills with the character chosen above all that is the same and together."};
	for (int i = 0; i < 5; i ++) tools [i]->value (i == tool);
	for (int i = 0; i < 3; i ++) colours [i]->value (tool == PAINT && col == i);
	name->label (which == TITLE ? tr ("Title") : tr ("Ending"));
	help->copy_label (stamp ? tr ("Click to put it. The right button, or ESC, ends.") : tr (helps [tool]));
	help->labelcolor (dimColour ());
	ed->redraw ();
	if (ed->onChange) ed->onChange ();
}

static ScreenEditor::Impl *impl (void *p) { return (ScreenEditor::Impl *) p; }

ScreenEditor::ScreenEditor (int X, int Y, int WW, int HH) : Fl_Group (X, Y, WW, HH), d (new Impl) {
	const int M = 8, right = 260;
	d->ed = this;
	int cw = WW - right - 3 * M;
	Fl_Group *l = new Fl_Group (X, Y, cw + M, HH);
	Fl_Group *bar = new Fl_Group (X + M, Y + M, cw, 26);
	d->name = new Fl_Box (X + M, Y + M, 74, 26);
	d->name->labelfont (FL_HELVETICA_BOLD);
	d->name->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	static const struct { const char *label; int w; } names [] = {{"&Characters", 86}, {"&Paint", 56}, {"Te&xt", 56}, {"Select", 92}, {"Fill", 70}};
	int bx = X + M + 78;
	auto button = [&] (Fl_Button *&b, const char *label, int w) {
		b = new Fl_Toggle_Button (bx, Y + M, w, 26, label);
		if (darkTheme ()) b->selection_color (FL_SELECTION_COLOR);
		b->clear_visible_focus ();
		bx += w + 2;
	};
	auto addTool = [&] (int i) {
		button (d->tools [i], tr (names [i].label), names [i].w);
		d->tools [i]->callback ([] (Fl_Widget *w, void *p) { for (int i = 0; i < 5; i ++) if (w == impl (p)->tools [i]) impl (p)->ed->tool ((Tool) i); }, d);
	};
	addTool (CHARACTERS);
	addTool (PAINT);
	static const char *colourNames [] = {"White", "Black", "Grey"};
	for (int i : {BLACK, WHITE, GREY}) {
		button (d->colours [i], tr (colourNames [i]), 54);
		d->colours [i]->callback ([] (Fl_Widget *w, void *p) { for (int i = 0; i < 3; i ++) if (w == impl (p)->colours [i]) impl (p)->ed->colour (i); }, d);
	}
	bx += 6;
	addTool (TEXT);
	addTool (SELECT);
	addTool (FILL);
	bar->resizable (nullptr);
	bar->end ();
	d->canvas = new ScreenCanvas (X + M, Y + 36, cw, HH - 36 - 36, d);
	Fl_Group *ops = new Fl_Group (X + M, Y + HH - 30, cw, 26);
	static const struct { const char *label, *tip; int op, w; } opList [] = {
		{"Flip @<->", "Flip left and right (H)", GfxEditor::FLIP_H, 70}, {"Flip @8<->", "Flip up and down (V)", GfxEditor::FLIP_V, 70}, {"Invert", "Black for white (I)", GfxEditor::INVERT, 60},
		{"@<-", "Move one character (CTRL + cursors)", GfxEditor::LEFT, 28}, {"@->", "Move one character (CTRL + cursors)", GfxEditor::RIGHT, 28},
		{"@8->", "Move one character (CTRL + cursors)", GfxEditor::UP, 28}, {"@2->", "Move one character (CTRL + cursors)", GfxEditor::DOWN, 28}, {"Clear", "All black (DEL)", GfxEditor::CLEAR, 60}};
	struct OpData : public Fl_Callback_User_Data { Impl *d; int op; OpData (Impl *d, int op) : d (d), op (op) {} };
	bx = X + M;
	for (auto &o : opList) {
		Fl_Button *b = new Fl_Button (bx, Y + HH - 30, o.w, 26, tr (o.label));
		b->tooltip (tr (o.tip));
		b->clear_visible_focus ();
		b->callback ([] (Fl_Widget *, void *p) { OpData *o = (OpData *) p; o->d->ed->apply ((GfxEditor::Op) o->op); });
		b->user_data (new OpData (d, o.op), true);
		bx += o.w + 2;
	}
	ops->resizable (nullptr);
	ops->end ();
	l->resizable (d->canvas);
	l->end ();

	int rx = X + WW - right;
	Fl_Group *r = new Fl_Group (rx, Y, right, HH);
	Fl_Box *t = new Fl_Box (rx, Y + M, 150, 26, tr ("Characters"));
	t->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
	Fl_Light_Button *g = new Fl_Light_Button (rx + 176, Y + M, 80, 26, tr ("Grid"));
	g->value (1);
	g->clear_visible_focus ();
	g->callback ([] (Fl_Widget *w, void *p) { impl (p)->grid = ((Fl_Light_Button *) w)->value (); impl (p)->canvas->redraw (); }, d);
	d->palette = new ScreenPalette (rx, Y + 42, d);
	d->inverse = new Fl_Check_Button (rx, Y + 180, 256, 24, tr ("Text: white on black"));
	d->inverse->value (1);
	d->inverse->clear_visible_focus ();
	d->help = new Fl_Box (rx, Y + 212, 252, HH - 212 - M);
	d->help->align (FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_TOP | FL_ALIGN_WRAP);
	d->help->labelsize (13);
	r->resizable (d->help);
	r->end ();
	end ();
	resizable (l);
	d->refresh ();
}

ScreenEditor::~ScreenEditor () { clear (); delete d; }

void ScreenEditor::open (const std::string &folder) {
	d->folder = folder;
	d->sel = Rect ();
	d->stamp = false;
	for (int i = 0; i < 2; i ++) {
		ScreenDoc n;
		if (!n.file.load (folder + FILES [i], n.error)) n.error = folder + FILES [i] + ":\n" + n.error;
		n.saved = n.file.text ();
		d->docs [i] = n;
	}
	d->refresh ();
}

bool ScreenEditor::dirty () const { return d->docs [0].dirty () || d->docs [1].dirty (); }

bool ScreenEditor::conflict () const {
	std::string t;
	for (auto &c : d->docs) if (c.dirty () && readFile (c.file.path (), t)) {
		// As this program would write it: the layout may be another
		ScreenFile f;
		std::string err;
		if (!f.parse (t, err) || f.text () != c.saved) return true;
	}
	return false;
}

bool ScreenEditor::save (std::string &err) {
	for (auto &c : d->docs) {
		if (!c.dirty ()) continue;
		if (!c.file.save (err)) { err = c.file.path () + ": " + err; return false; }
		c.saved = c.file.text ();
	}
	return true;
}

void ScreenEditor::checkOutside () {
	for (int i = 0; i < 2; i ++) {
		ScreenDoc &c = d->docs [i];
		ScreenFile f;
		std::string err;
		if (c.dirty () || !f.load (d->folder + FILES [i], err) || (c.error.empty () && f.text () == c.saved)) continue;
		c.before ();
		c.file = f;
		c.saved = f.text ();
		c.error.clear ();
		d->refresh ();
	}
}

void ScreenEditor::screen (int w) { d->which = w; d->refresh (); }
int ScreenEditor::screen () const { return d->which; }
void ScreenEditor::tool (Tool t) {
	d->tool = t;
	d->stamp = false;
	if (t != SELECT) d->sel = Rect ();
	d->refresh ();
	d->canvas->take_focus ();
}
void ScreenEditor::colour (int c) { d->col = c; tool (PAINT); }

void ScreenEditor::undo () {
	ScreenDoc &c = d->doc ();
	if (c.undos.empty ()) return;
	c.redos.push_back (c.file.cells);
	c.file.cells = c.undos.back ();
	c.undos.pop_back ();
	d->refresh ();
}

void ScreenEditor::redo () {
	ScreenDoc &c = d->doc ();
	if (c.redos.empty ()) return;
	c.undos.push_back (c.file.cells);
	c.file.cells = c.redos.back ();
	c.redos.pop_back ();
	d->refresh ();
}

void ScreenEditor::copy () {
	if (!d->sel.w) { d->status (tr ("Select something first")); return; }
	d->clip.clear ();
	d->clipW = d->sel.w; d->clipH = d->sel.h;
	for (int y = 0; y < d->clipH; y ++) for (int x = 0; x < d->clipW; x ++) d->clip.push_back (d->at (d->sel.x + x, d->sel.y + y));
	d->status (tr ("Copied"));
}

void ScreenEditor::paste () {
	if (d->clip.empty ()) return;
	d->stamp = true;
	d->canvas->take_focus ();
	d->refresh ();
}

void ScreenEditor::apply (GfxEditor::Op op) {
	Rect r = d->sel;
	if (!d->doc ().error.empty ()) return;
	if (!r.w) { r.w = W; r.h = H; }
	std::vector<uint8_t> v;
	for (int y = 0; y < r.h; y ++) for (int x = 0; x < r.w; x ++) v.push_back (d->at (r.x + x, r.y + y));
	int stay = 0;
	auto mirror = [&] (int c, bool vertical) { int m = mirrorChar (c, vertical); if (m < 0) { m = c; stay ++; } return m; };
	d->doc ().before ();
	for (int y = 0; y < r.h; y ++) for (int x = 0; x < r.w; x ++) {
		int fx = x, fy = y;
		switch (op) {
			case GfxEditor::FLIP_H: fx = r.w - 1 - x; break;
			case GfxEditor::FLIP_V: fy = r.h - 1 - y; break;
			case GfxEditor::LEFT: fx = (x + 1) % r.w; break;
			case GfxEditor::RIGHT: fx = (x + r.w - 1) % r.w; break;
			case GfxEditor::UP: fy = (y + 1) % r.h; break;
			case GfxEditor::DOWN: fy = (y + r.h - 1) % r.h; break;
			default: break;
		}
		int c = v [fy * r.w + fx];
		if (op == GfxEditor::FLIP_H) c = mirror (c, false);
		if (op == GfxEditor::FLIP_V) c = mirror (c, true);
		if (op == GfxEditor::INVERT) c ^= 0x80;
		if (op == GfxEditor::CLEAR) c = 0x80;
		d->at (r.x + x, r.y + y) = (uint8_t) c;
	}
	d->doc ().unneeded ();
	d->refresh ();
	if (stay) d->status (std::to_string (stay) + (stay == 1 ? tr (" character has") : tr (" characters have")) + tr (" no mirror image: moved, but not flipped"));
}

// --- PNG ---------------------------------------------------------------------------

bool ScreenEditor::exportPng (const std::string &file, std::string &err) {
	std::vector<uint8_t> v (256 * 192);
	for (int i = 0; i < W * H; i ++) character (v, 256, d->doc ().file.cells [i], i % W * 8, i / W * 8, 1);
	if (fl_write_png (file.c_str (), v.data (), 256, 192, 1)) { err = tr ("can't write it"); return false; }
	return true;
}

bool ScreenEditor::importPng (const std::string &file, std::string &err) {
	Fl_PNG_Image img (file.c_str ());
	if (img.fail () || !img.d ()) { err = tr ("it is not a PNG"); return false; }
	if (img.data_w () != 256 || img.data_h () != 192) { err = tr ("it should be 256 x 192"); return false; }
	const uint8_t *px = (const uint8_t *) img.data () [0];
	int n = img.d (), ld = img.ld () ? img.ld () : 256 * n, bad = 0;
	Cells c;
	std::string where;
	for (int i = 0; i < W * H; i ++) {
		uint8_t rows [8] = {0};
		for (int y = 0; y < 8; y ++) for (int x = 0; x < 8; x ++) {
			const uint8_t *q = px + (i / W * 8 + y) * ld + (i % W * 8 + x) * n;
			if ((n < 3 ? q [0] * 3 : q [0] + q [1] + q [2]) < 384) rows [y] |= 0x80 >> x;
		}
		int code = charFromPixels (rows);
		if (code < 0 && !bad ++) where = std::to_string (i % W) + ", " + std::to_string (i / W);
		c [i] = code < 0 ? 0x80 : (uint8_t) code;
	}
	if (bad) { err = std::to_string (bad) + tr (" squares of 8x8 are not characters of the ZX81. The first one: ") + where; return false; }
	d->doc ().before ();
	d->doc ().file.cells = c;
	d->doc ().unneeded ();
	d->refresh ();
	return true;
}
