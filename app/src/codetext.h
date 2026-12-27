// codetext.h - Fl_Text_Display and Fl_Text_Editor, right also where the letters
// are not a whole number of pixels wide, as in Windows with the screen at 150%
// Copyleft 2026 The Mojon Twins

#pragma once

#include <FL/Fl.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/fl_draw.H>
#include <cmath>

template <class B> class Code : public B {
public:
	Code (int x, int y, int w, int h) : B (x, y, w, h) {}

	void draw () override {
		// FLTK finds the tab stops with int (x / tab): if a tab is not a whole number
		// of pixels, x can be a hair before the stop, and the next tab adds nothing.
		// So letters are a number of quarters of a pixel wide. As in Churrera
		this->mColumnScale = 0;
		this->x_to_col (0);
		if (this->mColumnScale < 1) this->mColumnScale = this->textsize () * 0.6;
		this->mColumnScale = std::floor (this->mColumnScale * 4 + 0.5) / 4;
		B::draw ();
		#ifdef _WIN32
			underscores ();
		#endif
	}

private:
	// In Windows the space under the letters is rounded down, and the underscore of
	// Courier New is just there: the line below covers it. Here it is again
	void underscores () {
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
				Fl_Color c = this->textcolor ();
				if (this->mStyleBuffer && p < this->mStyleBuffer->length ()) {
					int s = (unsigned char) this->mStyleBuffer->byte_at (p) - 'A';
					if (s >= 0 && s < this->mNStyles) c = this->mStyleTable [s].color;
				}
				if (b->primary_selection ()->includes (p)) c = fl_contrast (c, Fl::focus () == this ? this->selection_color () : fl_color_average (this->color (), this->selection_color (), 0.6f));
				fl_color (c);
				fl_rectf (x, y + this->mMaxsize - 1, cw, 1);
			}
		}
		fl_pop_clip ();
	}
};
