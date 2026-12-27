// gfx.h - Tiles and sprites made of ZX81 characters: the file, and painting
// with dots. No user interface here
// Copyleft 2026 The Mojon Twins
//
// A cell (a tile, or a frame of a sprite) is 4x4 characters. A character is
// 2x2 dots, and there is one for each combination of black and white dots.
// Grey is only in half characters, two dots side by side, and then the other
// half has to be all of one colour.

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

typedef std::array<uint8_t, 16> Cell;	// Character codes, by rows

enum Dot { WHITE = 0, BLACK = 1, GREY = 2 };

// The dots of a character (upper left, upper right, lower left, lower
// right). False if it isn't made of dots: letters, numbers and signs
bool charToDots (int code, int dots [4]);
// The character with these dots, or -1
int dotsToChar (const int dots [4]);
// Paints dot 0 to 3 of a character: what it becomes. In a character with
// grey, or with the grey brush, the two dots of the half are painted
int paintDot (int code, int dot, int colour);
// A pixel (0 to 7, 0 to 7) of a character: true if black
bool charPixel (int code, int x, int y);
// A code the ZX81 can show (the others would be executed)
inline bool goodCode (int code) { return code >= 0 && code < 256 && !(code & 0x40); }
// The character with these 8 rows of pixels (1 = black), or -1
int charFromPixels (const uint8_t rows [8]);

// What they return: how many characters have no mirror image, and stay
int flipHorizontal (Cell &c);
int flipVertical (Cell &c);
void invert (Cell &c);
void shift (Cell &c, int dx, int dy);	// By characters. What goes out comes back
Cell filled (int code);

// Its mirror image, or -1 if there is none
int mirrorChar (int code, bool vertical);
// The code of a letter, a number or a sign (small letters too), or -1
int charFromAscii (int c);

// A full screen, 32x24 characters (gfx/title.txt, gfx/ending.txt; see
// utils/scr81.c). When it is saved, the comments stay
class ScreenFile {
public:
	static const int W = 32, H = 24;
	std::array<uint8_t, W * H> cells;
	ScreenFile () { cells.fill (0x80); }

	bool load (const std::string &file, std::string &err);
	bool save (std::string &err);
	bool parse (const std::string &text, std::string &err);
	const std::string &path () const { return file; }
	std::string text () const;			// As it would be saved

private:
	std::string file;
	std::vector<std::string> before, after;	// Lines without characters
	bool crlf = false;
};

// A .txt with cells (gfx/tiles.txt, gfx/sprites.txt; see utils/ts81.c). When
// it is saved, the comments and the layout stay
class GfxFile {
public:
	std::vector<Cell> cells;

	bool load (const std::string &file, std::string &err);
	bool save (std::string &err);
	bool saveAs (const std::string &file, std::string &err);
	const std::string &path () const { return file; }
	std::string text () const;			// As it would be saved
	bool parse (const std::string &text, std::string &err);

private:
	// A line of the file. The cells it has, if it is a row of a strip
	struct Line {
		std::string text;				// If it has no cells
		int first = -1, count = 0, row = 0;
		std::string before, after;		// What is around the numbers
	};
	std::string file;
	std::vector<Line> lines;
	bool crlf = false, lastNewline = true;
	size_t inLines = 0;					// How many cells the lines have
};
