// look.h - The theme, light or dark, and the font of the code
// Copyleft 2026 The Mojon Twins

#pragma once

#include <FL/Fl.H>
#include <string>
#include <utility>
#include <vector>

void setTheme (bool dark);
bool darkTheme ();
Fl_Color dimColour ();					// For the texts that help
Fl_Color errorColour ();

struct CodeFont { Fl_Font regular = FL_COURIER, bold = FL_COURIER_BOLD, italic = FL_COURIER_ITALIC; int size = 14; };
extern CodeFont codeFont;
// One of the system's by its name, or Courier if it is empty or it is not there
void setCodeFont (const std::string &name, int size);
// The ones there are, but for their bold and italic
std::vector<std::pair<std::string, Fl_Font>> systemFonts ();
