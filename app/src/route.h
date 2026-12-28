// route.h - Where an enemy goes, in the maps
// Copyleft 2026 The Mojon Twins

#pragma once

#include <FL/fl_draw.H>
#include <algorithm>
#include <cstdlib>

// The way of an enemy from tile x1, y1 to x2, y2 and back. ox, oy: middle of tile 0, 0.
// px: size of a tile. On both axes, each one goes and comes back on its own at
// the same speed (ENABLE_DIAGONAL_ENEMS), so it bounces inside the rectangle
inline void drawRoute (int x1, int y1, int x2, int y2, int ox, int oy, int px) {
	int w = std::abs (x2 - x1), h = std::abs (y2 - y1), sx = x2 < x1 ? -1 : 1, sy = y2 < y1 ? -1 : 1;
	auto at = [] (int t, int n) { t %= 2 * n; return std::min (t, 2 * n - t); };
	if (!w || !h) { fl_line (ox + x1 * px, oy + y1 * px, ox + x2 * px, oy + y2 * px); return; }
	int t = 0;
	do {
		int n = std::min (w - t % w, h - t % h);        // To the next bounce
		fl_line (ox + (x1 + sx * at (t, w)) * px, oy + (y1 + sy * at (t, h)) * px,
			ox + (x1 + sx * at (t + n, w)) * px, oy + (y1 + sy * at (t + n, h)) * px);
		t += n;
	} while (t % (2 * w) || t % (2 * h));
}
