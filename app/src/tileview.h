// tileview.h - The tileset, tile by tile: behaviours, selection, and
// dragging tiles to rearrange them
// Copyleft 2026 The Mojon Twins
//
// Click a tile: it is selected (onSelect). Drag it onto another tile: they
// swap; drag it between two tiles (near the edge of one): it moves there and
// the rest shift (onReorder gets the new order: order [i] = the old number
// of the tile that goes to place i).

#pragma once

#include <FL/Fl_Widget.H>
#include <FL/Fl_RGB_Image.H>

#include <functional>
#include <string>
#include <vector>

class TileView : public Fl_Widget {
public:
	TileView (int x, int y, int w, int h);
	~TileView ();

	// The tileset: RGB pixels, iw x ih, tiles of ts x ts. Shown at zoom z.
	void setImage (const std::vector<unsigned char> &rgb, int iw, int ih, int ts, int z);
	std::vector<int> behs;					// per tile (shown if not 0)
	std::vector<std::string> labels;		// per tile, short (shown on the tile)
	int selected = -1;
	bool canDrag = true;					// false: clicks only
	int count () const { return cols * rows; }

	std::function<void (int)> onSelect;
	std::function<void (const std::vector<int> &)> onReorder;

	void draw () override;
	int handle (int e) override;

private:
	Fl_RGB_Image *img = nullptr;
	std::vector<unsigned char> pix;
	int tsz = 16, zoom = 3, cols = 0, rows = 0;
	// Dragging
	int from = -1, pushX = 0, pushY = 0, target = -1, insertAt = -1;
	bool dragging = false;
	int tileAt (int mx, int my, double &fx) const;
	void tileRect (int t, int &x, int &y) const;
};
