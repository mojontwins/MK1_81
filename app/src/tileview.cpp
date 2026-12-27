// tileview.cpp - See tileview.h
// Copyleft 2026 The Mojon Twins

#include "tileview.h"

#include <FL/Fl.H>
#include <FL/fl_draw.H>

#include <algorithm>

TileView::TileView (int x, int y, int w, int h) : Fl_Widget (x, y, w, h) {
	box (FL_FLAT_BOX);
	color (fl_rgb_color (40, 40, 40));
}

TileView::~TileView () { delete img; }

void TileView::setImage (const std::vector<unsigned char> &rgb, int iw, int ih, int ts, int z) {
	tsz = ts; zoom = z;
	cols = iw / ts; rows = ih / ts;
	pix.assign ((size_t) iw * z * ih * z * 3, 0);
	for (int y = 0; y < ih * z; y ++)
		for (int x = 0; x < iw * z; x ++)
			for (int c = 0; c < 3; c ++)
				pix [((size_t) y * iw * z + x) * 3 + c] = rgb [((size_t) (y / z) * iw + x / z) * 3 + c];
	delete img;
	img = new Fl_RGB_Image (pix.data (), iw * z, ih * z, 3);
	redraw ();
}

// Tiles have a 1 pixel gap between them
void TileView::tileRect (int t, int &tx, int &ty) const {
	int s = tsz * zoom + 1;
	tx = x () + 4 + (t % cols) * s;
	ty = y () + 4 + (t / cols) * s;
}

int TileView::tileAt (int mx, int my, double &fx) const {
	int s = tsz * zoom + 1;
	int lx = mx - x () - 4, ly = my - y () - 4;
	if (lx < 0 || ly < 0) return -1;
	int c = lx / s, r = ly / s;
	if (c >= cols || r >= rows) return -1;
	fx = (double) (lx - c * s) / (tsz * zoom);
	return r * cols + c;
}

void TileView::draw () {
	draw_box ();
	if (!img) return;
	int s = tsz * zoom;
	fl_push_clip (x (), y (), w (), h ());
	for (int t = 0; t < count (); t ++) {
		int tx, ty;
		tileRect (t, tx, ty);
		int sx = (t % cols) * s, sy = (t / cols) * s;
		img->draw (tx, ty, s, s, sx, sy);
		// The number (top left) and the special label
		fl_font (FL_HELVETICA, 10);
		char n [16];
		snprintf (n, sizeof n, "%d", t);
		int lw = (int) fl_width (n) + 4;
		fl_color (fl_rgb_color (0, 0, 0));
		fl_rectf (tx, ty, lw, 12);
		fl_color (fl_rgb_color (200, 200, 200));
		fl_draw (n, tx + 2, ty + 10);
		if (t < (int) labels.size () && !labels [t].empty ()) {
			fl_font (FL_HELVETICA_BOLD, 10);
			int w2 = (int) fl_width (labels [t].c_str ()) + 4;
			fl_color (fl_rgb_color (255, 220, 0));
			fl_rectf (tx + s - w2, ty, w2, 12);
			fl_color (FL_BLACK);
			fl_draw (labels [t].c_str (), tx + s - w2 + 2, ty + 10);
		}
		// The behaviour (bottom right)
		if (t < (int) behs.size () && behs [t]) {
			fl_font (FL_HELVETICA_BOLD, 12);
			snprintf (n, sizeof n, "%d", behs [t]);
			int bw = (int) fl_width (n) + 6;
			fl_color (fl_rgb_color (220, 40, 40));
			fl_rectf (tx + s - bw, ty + s - 15, bw, 15);
			fl_color (FL_WHITE);
			fl_draw (n, tx + s - bw + 3, ty + s - 3);
		}
	}
	// Selection, and where a drag would go
	if (selected >= 0 && selected < count ()) {
		int tx, ty; tileRect (selected, tx, ty);
		fl_color (FL_YELLOW);
		fl_line_style (FL_SOLID, 3);
		fl_rect (tx - 1, ty - 1, s + 2, s + 2);
		fl_line_style (0);
	}
	if (dragging && from >= 0) {
		int tx, ty;
		tileRect (from, tx, ty);
		fl_color (fl_rgb_color (120, 120, 255));
		fl_line_style (FL_DASH, 2);
		fl_rect (tx, ty, s, s);
		fl_line_style (0);
		if (insertAt >= 0) {
			// A bar where it would go
			bool end = insertAt == count ();
			tileRect (end ? insertAt - 1 : insertAt, tx, ty);
			if (end) tx += s + 1;
			fl_color (fl_rgb_color (0, 255, 120));
			fl_rectf (tx - 3, ty - 2, 4, s + 4);
		} else if (target >= 0 && target != from) {
			tileRect (target, tx, ty);
			fl_color (fl_rgb_color (0, 255, 120));
			fl_line_style (FL_SOLID, 3);
			fl_rect (tx - 1, ty - 1, s + 2, s + 2);
			fl_line_style (0);
		}
		// The tile under the pointer
		int mx = Fl::event_x () - s / 2, my = Fl::event_y () - s / 2;
		img->draw (mx, my, s, s, (from % cols) * s, (from / cols) * s);
		fl_color (FL_WHITE);
		fl_rect (mx, my, s, s);
	}
	fl_pop_clip ();
}

int TileView::handle (int e) {
	double fx = 0;
	switch (e) {
	case FL_PUSH:
		if (Fl::event_button () != FL_LEFT_MOUSE) return 0;
		from = tileAt (Fl::event_x (), Fl::event_y (), fx);
		pushX = Fl::event_x (); pushY = Fl::event_y ();
		dragging = false; target = insertAt = -1;
		return 1;
	case FL_DRAG:
		if (from < 0 || !canDrag) return 1;
		if (!dragging && (abs (Fl::event_x () - pushX) > 4 || abs (Fl::event_y () - pushY) > 4)) dragging = true;
		if (dragging) {
			int t = tileAt (Fl::event_x (), Fl::event_y (), fx);
			target = t; insertAt = -1;
			// Near the left or right edge: between two tiles
			if (t >= 0 && fx < 0.22) insertAt = t;
			else if (t >= 0 && fx > 0.78) insertAt = t + 1;
			// (a place that leaves it where it is: nothing)
			if (insertAt == from || insertAt == from + 1) insertAt = -1, target = -1;
			redraw ();
		}
		return 1;
	case FL_RELEASE: {
		int f = from;
		from = -1;
		if (f < 0) return 1;
		if (!dragging) {
			selected = f;
			redraw ();
			if (onSelect) onSelect (f);
			return 1;
		}
		dragging = false;
		std::vector<int> order (count ());
		for (int i = 0; i < count (); i ++) order [i] = i;
		bool changed = false;
		if (insertAt >= 0) {
			order.erase (order.begin () + f);
			order.insert (order.begin () + (insertAt > f ? insertAt - 1 : insertAt), f);
			changed = true;
		} else if (target >= 0 && target != f) {
			std::swap (order [f], order [target]);
			changed = true;
		}
		redraw ();
		if (changed && onReorder) onReorder (order);
		return 1;
	}
	}
	return Fl_Widget::handle (e);
}
