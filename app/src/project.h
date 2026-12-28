// project.h - What a game has besides its graphics: the settings (config.h)
// and the map, enemies and hotspots (a project of Aportador). No windows here
// Copyleft 2026 The Mojon Twins

#pragma once

#include "json.h"

#include <string>
#include <vector>

// dev/config.h. Its own sections and comments make the pages of the settings.
// Only the lines that change are written again
class Config {
public:
	struct Item {
		std::string name, value, comment, hint;	// hint: the comment above
		bool on = true;							// Not commented out
		bool hasValue = false;
		bool optional = false;					// It makes sense to turn it off
		size_t line = 0, valueCol = 0, commentCol = 0;
	};
	struct Page { std::string title; std::vector<int> items; std::string section; };	// section: the one it is in, if any

	std::vector<Item> items;
	std::vector<Page> pages;
	std::vector<int> behaviours;

	bool load (const std::string &file, std::string &err);
	bool save (std::string &err);
	bool dirty () const { return text () != saved; }
	bool changedOutside () const;
	const std::string &path () const { return file; }

	bool isOn (const std::string &name) const;
	int number (const std::string &name, int def = 0) const;
	// Changes an item, and its line
	void set (int item, bool on, const std::string &value);
	bool setNumber (const std::string &name, int value);	// True if it changes
	void setRoomW (int v);					// Off if it is 8
	void setBehaviour (int tile, int value);

	std::string text () const;				// As it is now

private:
	std::string file, saved;
	std::vector<std::string> lines;
	bool crlf = false;
	void parse ();
};

// The map: what is in map/mapa.apor or, if the game has none, in
// map/mapa.txt and enems/enems.txt
bool goodRoomW (int w);					// 8, 15 or 16

class Map {
public:
	struct Enemy { int type, x1, y1, x2, y2, speed; };
	struct Hotspot { int x = 0, y = 0, type = 0; };

	int w = 0, h = 0, roomH = 0, roomW = 8;	// In rooms, and tiles
	bool isApor = false;

	// Reads what there is. The size of the .txt files is in config.h
	bool load (const std::string &folder, const Config &c, std::string &err);
	bool changedOutside () const;
	int tile (int x, int y) const;
	std::vector<Enemy> enemies (int room) const;
	Hotspot hotspot (int room) const;
	std::vector<int> behaviours () const;

	// They change the project, and save () writes it if something changed
	void setTileset (const std::string &png);
	void setBehaviours (const std::vector<int> &b);
	// True if there was something in what is left out
	bool wouldLose (int w, int h, int roomH, int roomW) const;
	void resize (int w, int h, int roomH, int roomW);	// Nothing if roomW is wrong
	bool save (std::string &err);			// To map/mapa.apor

private:
	std::string folder, seen;
	Json j;
	bool changed = false;
	const Json *room (int n) const;
	bool fromText (const Config &c, std::string &err);
	bool check (std::string &err);
};

// Where the 16K go, from the files of the last build
struct Memory {
	struct Part { std::string name; int size; unsigned colour; };
	std::vector<Part> parts;
	int free = 0;						// Negative if it does not fit
	bool known = false;
};
Memory memory (const std::string &folder, const Config &c);
