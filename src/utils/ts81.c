// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// ts81.c
// Tiles or sprites, to 16 character codes each

#define TOOL "ts81"
#define USE_PNG
#include "common.h"

static const char *help =
	"Tiles or sprites (4x4 characters each) to 16 character codes per tile.\n\n"
	"  ts81 in.txt out.bin\n"
	"  ts81 in.png out.bin [rom=zx81.rom]\n\n"
	".txt  Rows of 8 hex digits (4 characters), 4 rows per tile. Tiles may sit side by\n"
	"      side separated by spaces, with an empty line between strips. ; is a comment.\n"
	".png  Width and height multiple of 32. Every 8x8 cell must be a ZX81 character.\n"
	"      Without a ROM only the block graphics are known. Black pixels are ink.\n";

#define MAX_TILES 256

static byte tiles [MAX_TILES * 16];
static int n_tiles;

static void from_txt (const char *fn) {
	int size, ln = 0, row = 0, per_row = 0, n, i, a, b;
	char *t = (char *) read_file (fn, &size), *l;

	while ((l = next_line (&t)) != NULL) {
		ln ++;
		n = 0;
		while (*(l += strspn (l, " \t"))) {
			if (n_tiles + n >= MAX_TILES) {
				die ("line %d: more than %d tiles", ln, MAX_TILES);
			}

			for (i = 0; i < 4; i ++) {
				a = hex_digit (l [0]);
				b = a < 0 ? -1 : hex_digit (l [1]);
				if (b < 0) {
					die ("line %d: expected groups of 8 hex digits", ln);
				}

				tiles [(n_tiles + n) * 16 + row * 4 + i] = a << 4 | b;
				l += 2;
			}

			if (*l && *l != ' ' && *l != '\t') {
				die ("line %d: expected groups of 8 hex digits", ln);
			}

			n ++;
		}

		if (n == 0) {
			if (row) {
				die ("line %d: a strip of tiles needs 4 rows", ln);
			}
		} else {
			if (row && n != per_row) {
				die ("line %d: rows of different width", ln);
			}

			per_row = n;
			row ++;
			if (row == 4) {
				row = 0;
				n_tiles += n;
			}
		}
	}

	if (row) {
		die ("line %d: a strip of tiles needs 4 rows", ln);
	}
}

static void from_png (const char *fn, const char *rom) {
	int w, h, x, y, i, c;
	byte *px = read_png (fn, &w, &h);

	if (w % 32 || h % 32) {
		die ("%s is %dx%d, both should be multiples of 32", fn, w, h);
	}

	if (w * h / 1024 > MAX_TILES) {
		die ("%s: more than %d tiles", fn, MAX_TILES);
	}

	charset (rom);
	for (y = 0; y < h; y += 32) {
		for (x = 0; x < w; x += 32) {
			for (i = 0; i < 16; i ++) {
				c = png_char (px, w, x + i % 4 * 8, y + i / 4 * 8);
				if (c < 0) {
					die ("tile %d, character %d, %d (pixel %d, %d) is not a ZX81 character%s", n_tiles, i % 4, i / 4,
						x + i % 4 * 8, y + i / 4 * 8, rom ? "" : ". Letters need rom=");
				}

				tiles [n_tiles * 16 + i] = c;
			}

			n_tiles ++;
		}
	}
}

int main (int argc, char **argv) {
	int i;

	if (argc < 3) {
		fputs (help, stderr);
		return 1;
	}

	if (has_ext (argv [1], ".png")) {
		from_png (argv [1], option (argc, argv, "rom"));
	} else {
		from_txt (argv [1]);
	}

	for (i = 0; i < n_tiles * 16; i ++) {
		if (tiles [i] & 0x40) {
			die ("tile %d, character %d, %d: $%02X would be executed, not drawn", i / 16, i % 4, i / 4 % 4, tiles [i]);
		}
	}

	write_file (argv [2], tiles, n_tiles * 16);
	printf ("%s: %d tiles, %d bytes\n", argv [2], n_tiles, n_tiles * 16);
	return 0;
}
