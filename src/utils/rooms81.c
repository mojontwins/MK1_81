// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// rooms81.c
// Map, enemies and hotspots to packed rooms. See docs/ult81.md

#define TOOL "rooms81"
#include "common.h"

static const char *help =
	"Map, enemies and hotspots to packed rooms. See docs/ult81.md\n\n"
	"  rooms81 MAP ENEMS rooms.bin rooms.h config.h [fixmappy]\n"
	"  rooms81 PROJECT.apor - rooms.bin rooms.h config.h\n\n"
	".apor  A project of Aportador: map, enemies and hotspots.\n"
	"MAP    .map  Raw, one byte per tile (Mappy). fixmappy subtracts 1 from tiles but 0.\n"
	"       .txt  One character per tile: 0-9, A-V for 0 to 31. Spaces, | and - are\n"
	"             ignored, so rooms can be separated. ; is a comment.\n"
	"ENEMS  .ene  Ponedor.\n"
	"       .txt  room N\n"
	"             enemy TYPE X1 Y1 X2 Y2 [STEPS]   Starts at X1 Y1. STEPS per cell: 1, 2, 4\n"
	"             object X Y | key X Y | refill X Y\n"
	"             Tile coordinates. With ENABLE_DIAGONAL_ENEMS, X1 and X2 can be different,\n"
	"             and Y1 and Y2 too.\n\n"
	"MAP_W, MAP_H, ROOM_H, and room_w if it is there, are read from config.h.\n";

#define MAX_ENEMS 3
#define MAX_ROOMS 256
#define T_LOCK    15

typedef struct {
	int t, x1, y1, x2, y2, mask;
} Enemy;

static Enemy enems [MAX_ROOMS][MAX_ENEMS];
static int n_enems [MAX_ROOMS];
static int hotspots [MAX_ROOMS][3];     // Type, x, y
static int diagonal;                    // ENABLE_DIAGONAL_ENEMS
static int map_w, map_h, room_w, room_h, n_rooms;

static void in_room (const char *where, int x, int y) {
	if (x < 0 || x >= room_w || y < 0 || y >= room_h) {
		die ("%s: %d, %d is out of the room", where, x, y);
	}
}

static void add_enemy (const char *where, int n, int t, int x1, int y1, int x2, int y2, int steps) {
	Enemy *e;

	if (t < 1 || t > 7) {
		die ("%s: type %d, should be 1 to 7", where, t);
	}

	if (x1 != x2 && y1 != y2 && !diagonal) {
		die ("%s: enemies move along one axis only, without ENABLE_DIAGONAL_ENEMS", where);
	}

	in_room (where, x1, y1);
	in_room (where, x2, y2);
	if (steps != 1 && steps != 2 && steps != 4) {
		die ("%s: 1, 2 or 4 steps per cell", where);
	}

	if (n_enems [n] == MAX_ENEMS) {
		die ("%s: more than %d enemies in room %d", where, MAX_ENEMS, n);
	}

	e = &enems [n][n_enems [n] ++];
	e->t = t;
	e->x1 = x1;
	e->y1 = y1;
	e->x2 = x2;
	e->y2 = y2;
	e->mask = steps - 1;
}

static void add_hotspot (const char *where, int n, int t, int x, int y) {
	if (t < 1 || t > 3) {
		die ("%s: hotspot type %d, should be 1 to 3", where, t);
	}

	in_room (where, x, y);
	if (hotspots [n][0]) {
		die ("%s: two hotspots in room %d", where, n);
	}

	hotspots [n][0] = t;
	hotspots [n][1] = x;
	hotspots [n][2] = y;
}

static void enems_txt (const char *fn) {
	int size, ln = 0, n = -1, nv, v [7], ok;
	char *t = (char *) read_file (fn, &size), *l, *p, *end, where [300], word [32];

	while ((l = next_line (&t)) != NULL) {
		ln ++;
		if (sscanf (l, "%31s", word) != 1) {
			continue;
		}

		snprintf (where, sizeof where, "%.200s, line %d", fn, ln);
		p = l + strspn (l, " \t");
		p += strcspn (p, " \t");
		ok = 1;
		for (nv = 0; ok && *(p += strspn (p, " \t")); nv ++) {
			if (nv == 7) {
				ok = 0;
				break;
			}

			v [nv] = (int) strtol (p, &end, 10);
			ok = end != p && (*end == 0 || *end == ' ' || *end == '\t');
			p = end;
		}

		if (ok && !strcmp (word, "room") && nv == 1) {
			n = v [0];
			if (n < 0 || n >= n_rooms) {
				die ("%s: there is no room %d", where, n);
			}
		} else if (ok && n < 0) {
			die ("%s: which room?", where);
		} else if (ok && !strcmp (word, "enemy") && (nv == 5 || nv == 6)) {
			add_enemy (where, n, v [0], v [1], v [2], v [3], v [4], nv == 6 ? v [5] : 1);
		} else if (ok && !strcmp (word, "object") && nv == 2) {
			add_hotspot (where, n, 1, v [0], v [1]);
		} else if (ok && !strcmp (word, "key") && nv == 2) {
			add_hotspot (where, n, 2, v [0], v [1]);
		} else if (ok && !strcmp (word, "refill") && nv == 2) {
			add_hotspot (where, n, 3, v [0], v [1]);
		} else {
			die ("%s: don't understand '%s'", where, l + strspn (l, " \t"));
		}
	}
}

// From Aportador and Ponedor: t, x1, y1, x2, y2, speed. 0 is static, 1 slow, 2 normal and
// 4 fast. For the engine, an enemy which ends where it starts does not move
static void add_ponedor (const char *where, int n, const int *v) {
	int still = v [5] <= 0;

	add_enemy (where, n, v [0], v [1], v [2], v [still ? 1 : 3], v [still ? 2 : 4], still ? 1 : v [5] == 1 ? 4 : v [5] < 4 ? 2 : 1);
}

// After the header, the enemies of every room, and then the hotspots of every room:
// x, y, type, or in old files just xy, type
static void enems_ene (const char *fn) {
	int size, n, i, k, per, hot, v [6];
	byte *e = read_file (fn, &size), *r;
	char where [300];

	if (size < 261 || e [256] != map_w || e [257] != map_h || e [258] != room_w || e [259] != room_h) {
		die ("%s is not for %dx%d rooms of %dx%d tiles", fn, map_w, map_h, room_w, room_h);
	}

	per = e [260];
	i = size - 261 - n_rooms * per * 8;
	hot = i / n_rooms;
	if (i != n_rooms * 2 && i != n_rooms * 3) {
		die ("%s has a wrong size", fn);
	}

	r = e + 261;
	for (n = 0; n < n_rooms; n ++) {
		snprintf (where, sizeof where, "%.200s, room %d", fn, n);
		for (i = 0; i < per; i ++, r += 8) {
			if (r [0]) {
				for (k = 0; k < 6; k ++) {
					v [k] = r [k];
				}

				add_ponedor (where, n, v);
			}
		}
	}

	for (n = 0; n < n_rooms; n ++, r += hot) {
		snprintf (where, sizeof where, "%.200s, room %d", fn, n);
		if (r [hot - 1]) {
			if (hot == 2) {
				add_hotspot (where, n, r [1], r [0] >> 4, r [0] & 15);
			} else {
				add_hotspot (where, n, r [2], r [0], r [1]);
			}
		}
	}
}

// ----------------------------------------------------------------------------
// .apor: JSON, and only what we need from it
// ----------------------------------------------------------------------------

static const char *js, *js_name;

static void js_bad (void) {
	die ("%s is not a project of Aportador", js_name);
}

static int js_next (void) {
	js += strspn (js, " \t\r\n");
	return *js;
}

static int js_is (int c) {
	if (js_next () != c) {
		return 0;
	}

	js ++;
	return 1;
}

static void js_need (int c) {
	if (!js_is (c)) {
		js_bad ();
	}
}

// The first characters of a string
static void js_string (char *s, int max) {
	int n = 0;

	js_need ('"');
	while (*js && *js != '"') {
		if (*js == '\\' && js [1]) {
			js ++;
		}

		if (n < max - 1) {
			s [n ++] = *js;
		}

		js ++;
	}

	s [n] = 0;
	js_need ('"');
}

static int js_number (void) {
	char *end;
	double v;

	js_next ();
	v = strtod (js, &end);
	if (end == js) {
		js_bad ();
	}

	js = end;
	return (int) v;
}

static void js_skip (void) {
	char s [8];
	int close, c = js_next ();

	if (c == '"') {
		js_string (s, sizeof s);
	} else if (c == '{' || c == '[') {
		close = c == '{' ? '}' : ']';
		js ++;
		if (js_is (close)) {
			return;
		}

		do {
			if (c == '{') {
				js_string (s, sizeof s);
				js_need (':');
			}

			js_skip ();
		} while (js_is (','));
		js_need (close);
	} else if (isalpha (c)) {
		while (isalpha ((byte) *js)) {
			js ++;
		}
	} else {
		js_number ();
	}
}

// Numbers of a list, the first max. Returns how many there are
static int js_list (int *v, int max) {
	int n = 0, x;

	js_need ('[');
	if (js_is (']')) {
		return 0;
	}

	do {
		x = js_number ();
		if (n < max) {
			v [n] = x;
		}

		n ++;
	} while (js_is (','));
	js_need (']');
	return n;
}

// Members of an object: for (js_need ('{'), more = !js_is ('}'); more; more = js_more ())
static int js_more (void) {
	if (js_is (',')) {
		return 1;
	}

	js_need ('}');
	return 0;
}

// The tiles, one byte each. The enemies and hotspots go to their place
static byte *read_apor (const char *fn, int *size) {
	int n = 0, max, more, more2, len, w = 0, h = 0, sw = 0, sh = 0, v [8], *row;
	char key [40], where [300];
	byte *map;

	js_name = fn;
	js = (char *) read_file (fn, &len);
	max = n_rooms * room_w * room_h;
	map = need (max);
	row = need ((map_w * room_w + 1) * sizeof *row);

	for (js_need ('{'), more = !js_is ('}'); more; more = js_more ()) {
		js_string (key, sizeof key);
		js_need (':');
		if (!strcmp (key, "map") || !strcmp (key, "screen")) {
			int is_map = key [0] == 'm';

			for (js_need ('{'), more2 = !js_is ('}'); more2; more2 = js_more ()) {
				js_string (key, sizeof key);
				js_need (':');
				if (!strcmp (key, "w")) {
					*(is_map ? &w : &sw) = js_number ();
				} else if (!strcmp (key, "h")) {
					*(is_map ? &h : &sh) = js_number ();
				} else if (is_map && !strcmp (key, "rows")) {
					js_need ('[');
					if (!js_is (']')) {
						do {
							int i, k = js_list (row, map_w * room_w);

							for (i = 0; i < k; i ++, n ++) {
								if (n < max && i < map_w * room_w) {
									map [n] = row [i] < 0 || row [i] > 255 ? 255 : row [i];
								}
							}
						} while (js_is (','));
						js_need (']');
					}
				} else {
					js_skip ();
				}
			}
		} else if (!strcmp (key, "screens")) {
			int room = 0;

			js_need ('[');
			if (js_is (']')) {
				continue;
			}

			do {
				snprintf (where, sizeof where, "%.200s, room %d", fn, room);
				for (js_need ('{'), more2 = !js_is ('}'); more2; more2 = js_more ()) {
					js_string (key, sizeof key);
					js_need (':');
					if (!strcmp (key, "hotspot")) {
						if (js_list (v, 8) >= 3 && v [2] && room < n_rooms) {
							add_hotspot (where, room, v [2], v [0], v [1]);
						}
					} else if (!strcmp (key, "enemies")) {
						js_need ('[');
						if (js_is (']')) {
							continue;
						}

						do {
							if (js_list (v, 8) >= 6 && v [0] && room < n_rooms) {
								add_ponedor (where, room, v);
							}
						} while (js_is (','));
						js_need (']');
					} else {
						js_skip ();
					}
				}

				room ++;
			} while (js_is (','));
			js_need (']');
		} else if (!strcmp (key, "map_from")) {
			die ("%s takes its map from another project, and it has to have it inside", fn);
		} else {
			js_skip ();
		}
	}

	if (w != map_w || h != map_h || sw != room_w || sh != room_h) {
		die ("%s has %dx%d rooms of %dx%d tiles, and config.h says %dx%d of %dx%d", fn, w, h, sw, sh, map_w, map_h, room_w, room_h);
	}

	free (row);
	*size = n;
	return map;
}

int main (int argc, char **argv) {
	int size, i, both, n, x, y, w, bits, top = 0, n_en = 0, n_hot [4] = { 0, 0, 0, 0 }, n_locks = 0, total, locks;
	byte *d, *map, *data, *cells;
	char *t, *l, what [32];
	FILE *f;
	Enemy *e;

	if (argc < 6) {
		fputs (help, stderr);
		return 1;
	}

	map_w = config_value (argv [5], "MAP_W");
	map_h = config_value (argv [5], "MAP_H");
	room_h = config_value (argv [5], "ROOM_H");
	if (room_h < 6 || room_h > 16) {
		die ("ROOM_H should be 6 to 16");
	}

	diagonal = config_on (argv [5], "ENABLE_DIAGONAL_ENEMS");
	room_w = config_default (argv [5], "ROOM_W", 8);
	if (room_w != 8 && room_w != 15 && room_w != 16) {
		die ("ROOM_W should be 8, 15 or 16");
	}

	if (room_w * room_h > 255) {
		die ("rooms can have 255 tiles at most");
	}

	n_rooms = map_w * map_h;
	if (map_w < 1 || map_h < 1 || n_rooms > MAX_ROOMS) {
		die ("the map should have 1 to %d rooms", MAX_ROOMS);
	}

	// Map

	if (has_ext (argv [1], ".apor")) {
		map = read_apor (argv [1], &size);
	} else if (d = read_file (argv [1], &size), has_ext (argv [1], ".txt")) {
		map = need (size);
		t = (char *) d;
		n = 0;
		while ((l = next_line (&t)) != NULL) {
			for (; *l; l ++) {
				if (isdigit ((byte) *l)) {
					map [n ++] = *l - '0';
				} else if (isalpha ((byte) *l)) {
					map [n ++] = toupper ((byte) *l) - 'A' + 10;
				}
			}
		}

		size = n;
	} else {
		map = d;
		for (i = 6; i < argc; i ++) {
			if (!strcmp (argv [i], "fixmappy")) {
				for (n = 0; n < size; n ++) {
					if (map [n]) {
						map [n] --;
					}
				}
			}
		}
	}

	w = map_w * room_w;
	if (size != n_rooms * room_w * room_h) {
		die ("%s has %d tiles, expected %d (%d x %d)", argv [1], size, n_rooms * room_w * room_h, w, map_h * room_h);
	}

	for (i = 0; i < size; i ++) {
		if (map [i] > 31) {
			die ("tile %d at %d, %d: only 0 to 31", map [i], i % w, i / w);
		}

		if (map [i] > top) {
			top = map [i];
		}
	}

	bits = top ? bit_length (top) : 1;

	// Enemies and hotspots

	if (has_ext (argv [1], ".apor")) {
		// They came with the map
	} else if (has_ext (argv [2], ".txt")) {
		enems_txt (argv [2]);
	} else {
		enems_ene (argv [2]);
	}

	// Pack. A byte per room, its length, and then the rooms

	data = need (n_rooms * 257);
	cells = need (room_w * room_h);
	total = n_rooms;
	for (n = 0; n < n_rooms; n ++) {
		Bits b = { NULL, 0, 0 };

		locks = 0;
		for (y = 0; y < room_h; y ++) {
			for (x = 0; x < room_w; x ++) {
				i = map [(n / map_w * room_h + y) * w + n % map_w * room_w + x];
				cells [y * room_w + x] = i;
				locks += i == T_LOCK;
			}
		}

		if (locks > 1) {
			die ("room %d has %d locks (tile %d). The engine remembers one per room", n, locks, T_LOCK);
		}

		n_locks += locks;
		ult81_pack (&b, cells, room_w * room_h, room_w, bits, 1);
		snprintf (what, sizeof what, "room %d", n);
		ult81_check (&b, 0, cells, room_w * room_h, room_w, bits, what);

		put_bits (&b, hotspots [n][0], 2);
		n_hot [hotspots [n][0]] ++;
		if (hotspots [n][0]) {
			put_bits (&b, hotspots [n][1], room_w == 8 ? 3 : 4);
			put_bits (&b, hotspots [n][2], 4);
		}

		put_bits (&b, n_enems [n], 2);
		n_en += n_enems [n];
		for (i = 0; i < n_enems [n]; i ++) {
			e = &enems [n][i];
			put_bits (&b, e->t, 3);
			both = e->y1 != e->y2 && e->x1 != e->x2;
			put_bits (&b, both ? 2 : e->y1 != e->y2, diagonal ? 2 : 1);
			put_bits (&b, e->mask, 2);
			put_bits (&b, e->x1, room_w == 8 ? 3 : 4);
			put_bits (&b, e->y1, 4);
			if (both) {
				put_bits (&b, e->x2, 4);
				put_bits (&b, e->y2, 4);
			} else {
				put_bits (&b, e->y1 != e->y2 ? e->y2 : e->x2, 4);
			}
		}

		size = (b.n + 7) / 8;
		if (size > 255) {
			die ("room %d takes %d bytes, 255 at most", n, size);
		}

		data [n] = size;
		memcpy (data + total, b.d, size);
		total += size;
		free (b.d);
	}

	write_file (argv [3], data, total);

	f = fopen (argv [4], "w");
	if (!f) {
		die ("can't write %s", argv [4]);
	}

	fprintf (f, "// Generated by rooms81. Do not edit\n");
	fprintf (f, "#define MAP_BITS_MARK           %d      // 1 << (8 - bits per tile). %d bits\n", 1 << (8 - bits), bits);
	fprintf (f, "#define MAP_OBJECTS             %d\n", n_hot [1]);
	fclose (f);

	printf ("%s: %d rooms, %d bytes, %.1f per room. %d bits per tile\n", argv [3], n_rooms, total, (double) total / n_rooms, bits);
	printf ("  %d enemies, %d objects, %d keys, %d locks\n", n_en, n_hot [1], n_hot [2], n_locks);
	if (n_hot [2] < n_locks) {
		printf ("  WARNING: fewer keys than locks\n");
	}

	return 0;
}
