// look.cpp - See look.h. The colours and the fonts are Churrera's
// Copyleft 2026 The Mojon Twins

#include "look.h"

#include <FL/Fl_Window.H>
#include <algorithm>
#include <cstring>

static bool dark = false;
CodeFont codeFont;

void setTheme (bool d) {
	dark = d;
	if (dark) {
		Fl::background (50, 50, 54);
		Fl::background2 (32, 32, 34);
		Fl::foreground (222, 222, 222);
		Fl::set_color (FL_SELECTION_COLOR, 50, 95, 160);
		Fl::set_color (FL_INACTIVE_COLOR, 110, 110, 110);
	} else {
		Fl::background (214, 214, 214);
		Fl::background2 (255, 255, 255);
		Fl::foreground (0, 0, 0);
		Fl::set_color (FL_SELECTION_COLOR, 0, 0, 128);
		Fl::set_color (FL_INACTIVE_COLOR, 128, 128, 128);
	}
	Fl::reload_scheme ();
	for (Fl_Window *w = Fl::first_window (); w; w = Fl::next_window (w)) w->redraw ();
}

bool darkTheme () { return dark; }
Fl_Color dimColour () { return dark ? fl_rgb_color (160, 160, 160) : fl_rgb_color (90, 90, 90); }
Fl_Color errorColour () { return dark ? fl_rgb_color (255, 110, 110) : fl_rgb_color (190, 0, 0); }

static int fonts () {
	static int n = Fl::set_fonts (nullptr);
	return n;
}

std::vector<std::pair<std::string, Fl_Font>> systemFonts () {
	std::vector<std::pair<std::string, Fl_Font>> v;
	for (int i = 0, n = fonts (); i < n; i ++) {
		int a = 0;
		const char *s = Fl::get_font_name ((Fl_Font) i, &a);
		if (s && *s && *s != '@' && !a) v.push_back ({s, (Fl_Font) i});
	}
	std::sort (v.begin (), v.end ());
	v.erase (std::unique (v.begin (), v.end (), [] (auto &a, auto &b) { return a.first == b.first; }), v.end ());
	return v;
}

void setCodeFont (const std::string &name, int size) {
	codeFont = CodeFont ();
	codeFont.size = size >= 6 && size <= 40 ? size : 14;
	if (name.empty ()) return;
	for (auto &f : systemFonts ()) if (f.first == name) {
		codeFont.regular = codeFont.bold = codeFont.italic = f.second;
		// The bold and the italic have the same name, with B or I in front
		std::string raw = Fl::get_font (f.second);
		for (int i = 0, n = fonts (); i < n; i ++) {
			const char *r = Fl::get_font ((Fl_Font) i);
			if (!r || raw.size () < 2 || strlen (r) != raw.size () || raw.compare (1, std::string::npos, r + 1) != 0) continue;
			if (r [0] == 'B') codeFont.bold = (Fl_Font) i;
			else if (r [0] == 'I') codeFont.italic = (Fl_Font) i;
		}
		return;
	}
}
