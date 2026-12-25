// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// scr81.c
// Full screens, packed. See docs/ult81.md

#define TOOL "scr81"
#define USE_PNG
#include "common.h"

static const char *help =
	"Full screen, 32x24 characters, packed. See docs/ult81.md\n\n"
	"  scr81 in.txt out.bin\n"
	"  scr81 in.png out.bin [rom=zx81.rom]\n\n"
	".txt  24 rows of 32 characters, as 64 hex digits. ; is a comment.\n"
	".png  256x192. Every 8x8 cell must be a ZX81 character. See ts81\n";

int main (int argc, char **argv) {
	byte d [768], cells [768], *px;
	const char *rom = option (argc, argv, "rom");
	char *t, *l;
	int i, n = 0, w, h, hi = -1, v;
	Bits b = { NULL, 0, 0 };

	if (argc < 3) {
		fputs (help, stderr);
		return 1;
	}

	if (has_ext (argv [1], ".png")) {
		px = read_png (argv [1], &w, &h);
		if (w != 256 || h != 192) {
			die ("%s is %dx%d, should be 256x192", argv [1], w, h);
		}

		charset (rom);
		for (n = 0; n < 768; n ++) {
			v = png_char (px, w, n % 32 * 8, n / 32 * 8);
			if (v < 0) {
				die ("character %d, %d is not a ZX81 character%s", n % 32, n / 32, rom ? "" : ". Letters need rom=");
			}

			d [n] = v;
		}
	} else {
		t = (char *) read_file (argv [1], &i);
		while ((l = next_line (&t)) != NULL) {
			for (; *l; l ++) {
				if (*l == ' ' || *l == '\t') {
					continue;
				}

				v = hex_digit (*l);
				if (v < 0) {
					die ("%s: '%c' is not a hex digit", argv [1], *l);
				}

				if (hi < 0) {
					hi = v;
				} else {
					if (n < 768) {
						d [n] = hi << 4 | v;
					}

					n ++;
					hi = -1;
				}
			}
		}

		if (n != 768 || hi >= 0) {
			die ("%s has %d characters, should be 768", argv [1], n);
		}
	}

	for (i = 0; i < 768; i ++) {
		if (d [i] & 0x40) {
			die ("character %d, %d: $%02X would be executed, not drawn", i % 32, i / 32, d [i]);
		}

		cells [i] = (d [i] & 63) | (d [i] >> 1 & 64);   // 7 bits: inverse, code
	}

	ult81_pack (&b, cells, 768, 32, 7, 0);
	ult81_check (&b, 0, cells, 768, 32, 7, "the screen");
	write_file (argv [2], b.d, (b.n + 7) / 8);
	printf ("%s: %d bytes\n", argv [2], (b.n + 7) / 8);
	return 0;
}
