// pane.h - A part of a page in an Fl_Tile: a background, and grips on its
// bottom or right edge that move the border (anywhere on them, not only
// within the few pixels Fl_Tile takes)
// Copyleft 2026 The Mojon Twins

#pragma once

#include <FL/Fl.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Tile.H>
#include <FL/Fl_Window.H>
#include <FL/Fl_Check_Button.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <array>
#include <vector>

static const int GRIP = 7;			// the grips' width

// An Fl_Tile that, when the window changes size, scales its panes (and the
// panes of the tiles in it) in proportion: Fl_Tile gives all the new room
// to the panes on the right and at the bottom. It keeps where its borders
// are as fractions (taken again when the user moves one), so making the
// window very small and big again gives the same layout. The panes in fixedH
// keep their height (the room goes to the panes below them).
// With a key, the borders the user leaves are kept (store) and come back
// the next time (restore ()), through the functions the app gives.
class ScaleTile : public Fl_Tile {
public:
	std::vector<Fl_Widget *> fixedH;
	std::string key;
	static std::function<void (const std::string &, const std::string &)> &store () {
		static std::function<void (const std::string &, const std::string &)> f; return f;
	}
	static std::function<std::string (const std::string &)> &load () {
		static std::function<std::string (const std::string &)> f; return f;
	}
	ScaleTile (int x, int y, int w, int h, const char *k = nullptr) : Fl_Tile (x, y, w, h) { if (k) key = k; }

	// The borders as they were left, if they were kept (and the panes are the same)
	void restore () {
		if (key.empty () || !load ()) return;
		std::string t = load () (key);
		std::vector<double> v;
		const char *p = t.c_str ();
		char *e;
		for (double d = strtod (p, &e); e != p; d = strtod (p, &e)) { v.push_back (d); p = e; while (*p == ' ') p ++; }
		if ((int) v.size () != 4 * children ()) return;
		remember ();							// (the fixed heights)
		for (int i = 0; i < children (); i ++) frac [i] = {v [4 * i], v [4 * i + 1], v [4 * i + 2], v [4 * i + 3]};
		for (auto &f : frac) for (double d : f) if (d < -0.01 || d > 1.01) { frac.clear (); return; }
		place (x (), y (), w (), h ());
	}
	// Keeps the borders as they are now
	void save () {
		if (key.empty () || !store ()) return;
		remember ();
		std::string t;
		char b [32];
		for (auto &f : frac) for (double d : f) { snprintf (b, sizeof b, "%.5f ", d); t += b; }
		store () (key, t);
	}

	// Where the borders are now
	void remember () {
		frac.clear ();
		fixH.clear ();
		if (w () <= 0 || h () <= 0) return;
		for (int i = 0; i < children (); i ++) {
			Fl_Widget *c = child (i);
			frac.push_back ({(double) (c->x () - x ()) / w (), (double) (c->y () - y ()) / h (),
				(double) (c->x () + c->w () - x ()) / w (), (double) (c->y () + c->h () - y ()) / h ()});
		}
		for (Fl_Widget *c : fixedH) fixH.push_back (c->h ());
	}

	void resize (int X, int Y, int W, int H) override {
		if (W == w () && H == h ()) { Fl_Tile::resize (X, Y, W, H); return; }
		if ((int) frac.size () != children ()) remember ();
		place (X, Y, W, H);
	}

	// The panes where the fractions say, in X, Y, W, H
	void place (int X, int Y, int W, int H) {
		Fl_Widget::resize (X, Y, W, H);
		int n = children ();
		std::vector<std::array<int, 4>> r (n);		// left, top, right, bottom
		for (int i = 0; i < n; i ++) {
			r [i] = {X + (int) (frac [i][0] * W + .5), Y + (int) (frac [i][1] * H + .5),
				X + (int) (frac [i][2] * W + .5), Y + (int) (frac [i][3] * H + .5)};
		}
		// The panes that keep their height: the border under them moves
		for (size_t k = 0; k < fixedH.size () && k < fixH.size (); k ++) {
			int i = find (fixedH [k]);
			if (i >= n) continue;
			int b = r [i][3], nb = std::max (r [i][1] + 10, std::min (r [i][1] + fixH [k], Y + H - 40));
			for (auto &q : r) {
				if (q [1] == b) q [1] = nb;
				if (q [3] == b) q [3] = nb;
			}
		}
		for (int i = 0; i < n; i ++) child (i)->resize (r [i][0], r [i][1], r [i][2] - r [i][0], r [i][3] - r [i][1]);
		init_sizes ();
		redraw ();
	}

	int handle (int e) override {
		int r = Fl_Tile::handle (e);
		if (e == FL_DRAG) remember ();		// (a border moved)
		if (e == FL_RELEASE) save ();
		return r;
	}

private:
	std::vector<std::array<double, 4>> frac;
	std::vector<int> fixH;
};

class Pane : public Fl_Group {
public:
	bool gripBottom = false, gripRight = false;
	Pane (int x, int y, int w, int h, bool b, bool r) : Fl_Group (x, y, w, h), gripBottom (b), gripRight (r) {
		box (FL_FLAT_BOX);
	}
	void draw () override {
		Fl_Group::draw ();
		Fl_Color bg = color (), dots = fl_color_average (FL_FOREGROUND_COLOR, bg, 0.55f);
		if (gripBottom) {
			int yy = y () + h () - GRIP;
			fl_color (bg); fl_rectf (x (), yy, w (), GRIP);
			fl_color (fl_color_average (FL_FOREGROUND_COLOR, bg, 0.2f)); fl_xyline (x (), y () + h () - 1, x () + w () - 1);
			fl_color (dots);
			int cx = x () + w () / 2;
			for (int i = -24; i <= 24; i += 4) { fl_rectf (cx + i, yy + 2, 2, 2); fl_rectf (cx + i + 2, yy + 4, 2, 2); }
		}
		if (gripRight) {
			int xx = x () + w () - GRIP;
			fl_color (bg); fl_rectf (xx, y (), GRIP, h () - (gripBottom ? GRIP : 0));
			fl_color (fl_color_average (FL_FOREGROUND_COLOR, bg, 0.2f)); fl_yxline (x () + w () - 1, y (), y () + h () - 1);
			fl_color (dots);
			int cy = y () + h () / 2;
			for (int i = -24; i <= 24; i += 4) { fl_rectf (xx + 2, cy + i, 2, 2); fl_rectf (xx + 4, cy + i + 2, 2, 2); }
		}
	}

	// The grips move the border (anywhere on them, not only on the line)
	int handle (int e) override {
		int ex = Fl::event_x (), ey = Fl::event_y ();
		bool onB = gripBottom && ey >= y () + h () - GRIP && !(gripRight && ex >= x () + w () - GRIP);
		bool onR = gripRight && ex >= x () + w () - GRIP;
		switch (e) {
		case FL_ENTER: case FL_MOVE:
			if (onB || onR) { window ()->cursor (onB ? FL_CURSOR_NS : FL_CURSOR_WE); cursorSet = true; return 1; }
			if (cursorSet) { window ()->cursor (FL_CURSOR_DEFAULT); cursorSet = false; }
			break;
		case FL_LEAVE:
			if (cursorSet) { window ()->cursor (FL_CURSOR_DEFAULT); cursorSet = false; }
			break;
		case FL_PUSH:
			if (onB || onR) { drag = onB ? 1 : 2; return 1; }
			break;
		case FL_DRAG:
			if (drag) {
				Fl_Tile *t = (Fl_Tile *) parent ();
				// (drag_intersection: within the panes' smallest sizes)
				if (drag == 1) t->drag_intersection (x (), y () + h (), x (), ey + GRIP / 2);
				else t->drag_intersection (x () + w (), y (), ex + GRIP / 2, y ());
				if (ScaleTile *s = dynamic_cast<ScaleTile *> (t)) s->remember ();
				t->redraw ();
				return 1;
			}
			break;
		case FL_RELEASE:
			if (drag) {
				drag = 0;
				if (ScaleTile *s = dynamic_cast<ScaleTile *> (parent ())) s->save ();
				return 1;
			}
			break;
		}
		return Fl_Group::handle (e);
	}

private:
	int drag = 0;
	bool cursorSet = false;
};

// Makes a button (or a check button) wide enough for its label (other
// languages have longer words), never narrower than it is; gives its width
inline int fitWidth (Fl_Widget *w) {
	if (!w->label ()) return w->w ();
	fl_font (w->labelfont (), w->labelsize ());
	int tw = 0, th = 0;
	fl_measure (w->label (), tw, th, 0);
	int nw = tw + (dynamic_cast<Fl_Check_Button *> (w) ? 30 : 20);
	if (nw > w->w ()) w->size (nw, w->h ());
	return w->w ();
}
