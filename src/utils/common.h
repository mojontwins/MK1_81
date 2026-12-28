// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// common.h
// Files, PNG, ZX81 characters and the ULT81 packer. Shared by the converters.
// Nothing but standard C.

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef unsigned char byte;

// ----------------------------------------------------------------------------
// Errors and files
// ----------------------------------------------------------------------------

static void die (const char *fmt, ...) {
	va_list a;

	fflush (stdout);
	fprintf (stderr, TOOL ": ");
	va_start (a, fmt);
	vfprintf (stderr, fmt, a);
	va_end (a);
	fprintf (stderr, "\n");
	exit (1);
}

static void *need (size_t n) {
	void *p = calloc (n + 1, 1);

	if (!p) {
		die ("no memory");
	}

	return p;
}

// The whole file, with a 0 after it
static byte *read_file (const char *fn, int *size) {
	FILE *f = fopen (fn, "rb");
	byte *d;
	long n;

	if (!f) {
		die ("can't open %s", fn);
	}

	fseek (f, 0, SEEK_END);
	n = ftell (f);
	rewind (f);
	d = need (n);
	if (fread (d, 1, n, f) != (size_t) n) {
		die ("can't read %s", fn);
	}

	fclose (f);
	*size = (int) n;
	return d;
}

static void write_file (const char *fn, const byte *d, int n) {
	FILE *f = fopen (fn, "wb");

	if (!f || fwrite (d, 1, n, f) != (size_t) n || fclose (f)) {
		die ("can't write %s", fn);
	}
}

static int has_ext (const char *fn, const char *ext) {
	int i, n = strlen (fn), e = strlen (ext);

	if (n < e) {
		return 0;
	}

	for (i = 0; i < e; i ++) {
		if (tolower ((byte) fn [n - e + i]) != ext [i]) {
			return 0;
		}
	}

	return 1;
}

// Lines of a text, without comments (;) nor line ends. NULL when there are no more
static char *next_line (char **text) {
	char *l = *text, *p;

	if (!l || !*l) {
		return NULL;
	}

	p = strchr (l, '\n');
	if (p) {
		*p = 0;
		*text = p + 1;
	} else {
		*text = NULL;
	}

	l [strcspn (l, ";\r")] = 0;
	return l;
}

// "name=value" in the arguments, or NULL
static const char *option (int argc, char **argv, const char *name) {
	int i, n = strlen (name);

	for (i = 1; i < argc; i ++) {
		if (!strncmp (argv [i], name, n) && argv [i][n] == '=') {
			return argv [i] + n + 1;
		}
	}

	return NULL;
}

// Value of a #define in config.h
// The number of a #define, or missing if it is not there. -1: it has to be there
static int config_default (const char *fn, const char *name, int missing) {
	int size, v, found = 0, value = 0;
	char *d = (char *) read_file (fn, &size), *t = d, *l, *p, key [64];

	while (t && *t) {
		l = t;
		p = strchr (l, '\n');
		if (p) {
			*p = 0;
			t = p + 1;
		} else {
			t = NULL;
		}

		if (sscanf (l, " #define %63s %d", key, &v) == 2 && !strcmp (key, name)) {
			value = v;
			found = 1;
		}
	}

	if (!found) {
		if (missing < 0) {
			die ("%s is not in %s", name, fn);
		}

		value = missing;
	}

	free (d);
	return value;
}

// Is there a #define of it, without // before?
static int config_on (const char *fn, const char *name) {
	int size, on = 0;
	char *d = (char *) read_file (fn, &size), *t = d, *l, key [64];

	while ((l = next_line (&t)) != NULL) {
		on |= sscanf (l, " #define %63s", key) == 1 && !strcmp (key, name);
	}

	free (d);
	return on;
}

static int config_value (const char *fn, const char *name) {
	return config_default (fn, name, -1);
}

// ----------------------------------------------------------------------------
// Bits. The highest goes first
// ----------------------------------------------------------------------------

typedef struct {
	byte *d;
	int n, max;                         // In bits
} Bits;

static void put_bit (Bits *b, int v) {
	if (b->n == b->max) {
		b->max = b->max ? b->max * 2 : 4096;
		b->d = realloc (b->d, b->max / 8);
		if (!b->d) {
			die ("no memory");
		}
	}

	if ((b->n & 7) == 0) {
		b->d [b->n >> 3] = 0;
	}

	if (v) {
		b->d [b->n >> 3] |= 0x80 >> (b->n & 7);
	}

	b->n ++;
}

static void put_bits (Bits *b, int v, int n) {
	while (n --) {
		put_bit (b, v >> n & 1);
	}
}

static int bit_length (int n) {
	int l = 0;

	while (n) {
		l ++;
		n >>= 1;
	}

	return l;
}

// Interlaced Elias gamma: 0 and a bit for each bit below the first, then 1
static void put_gamma (Bits *b, int n) {
	int i;

	for (i = bit_length (n) - 2; i >= 0; i --) {
		put_bit (b, 0);
		put_bit (b, n >> i & 1);
	}

	put_bit (b, 1);
}

static int get_bits (const Bits *b, int *pos, int n) {
	int v = 0;

	while (n --) {
		if (*pos >= b->n) {
			die ("internal error, no more bits");
		}

		v = v * 2 + (b->d [*pos >> 3] >> (7 - (*pos & 7)) & 1);
		(*pos) ++;
	}

	return v;
}

static int get_gamma (const Bits *b, int *pos) {
	int n = 1;

	while (!get_bits (b, pos, 1)) {
		n = n * 2 + get_bits (b, pos, 1);
	}

	return n;
}

// ----------------------------------------------------------------------------
// ULT81. See docs/ult81.md
// ----------------------------------------------------------------------------

#define LIT  0
#define LEFT 1
#define UP   2
#define FAR  0x3fffffff

// Row above cell p, or -1. zero_row: there is a row of 0 above the first one
static int cell_above (const byte *cells, int p, int width, int zero_row) {
	return p >= width ? cells [p - width] : zero_row ? 0 : -1;
}

// Adds the cheapest encoding of n cells to b. The cell before the first is 0.
static void ult81_pack (Bits *b, const byte *cells, int n, int width, int bits, int zero_row) {
	int (*cost) [3] = need ((n + 1) * sizeof *cost);
	int (*kind) [3] = need ((n + 1) * sizeof *kind);
	int (*len) [3] = need ((n + 1) * sizeof *len);
	int i, k, l, last, c, best [3], best_l [3];

	for (i = n - 1; i >= 0; i --) {
		best [LIT] = 1 + bits + cost [i + 1][LIT];
		best_l [LIT] = 1;
		for (k = LEFT; k <= UP; k ++) {
			best [k] = FAR;
			best_l [k] = 0;
			for (l = 0; i + l < n && l < 255; ) {
				if (k == UP) {
					c = cell_above (cells, i + l, width, zero_row);
				} else {
					c = i + l ? cells [i + l - 1] : 0;
				}

				if (c != cells [i + l]) {
					break;
				}

				l ++;
				c = 2 * bit_length (l) - 1 + cost [i + l][k];
				if (c < best [k]) {
					best [k] = c;
					best_l [k] = l;
				}
			}
		}

		// After a copy, the other kind of copy needs one bit less
		for (last = LIT; last <= UP; last ++) {
			cost [i][last] = best [LIT];
			kind [i][last] = LIT;
			for (k = LEFT; k <= UP; k ++) {
				if (k != last && best [k] < FAR) {
					c = best [k] + (last == LIT ? 2 : 1);
					if (c < cost [i][last]) {
						cost [i][last] = c;
						kind [i][last] = k;
					}
				}
			}

			len [i][last] = best_l [kind [i][last]];
		}
	}

	last = LIT;
	for (i = 0; i < n; i += l) {
		k = kind [i][last];
		l = len [i][last];
		if (k == LIT) {
			put_bit (b, 1);
			put_bits (b, cells [i], bits);
		} else {
			put_bit (b, 0);
			if (last == LIT) {
				put_bit (b, k == UP);
			}

			put_gamma (b, l);
		}

		last = k;
	}

	free (cost);
	free (kind);
	free (len);
}

// Unpacks as ult81.h does, from bit pos, and checks that the cells are right
static void ult81_check (const Bits *b, int pos, const byte *cells, int n, int width, int bits, const char *what) {
	byte *out = need (n + 256);
	int i = 0, l, last = LIT;

	while (i < n) {
		if (get_bits (b, &pos, 1)) {
			out [i ++] = get_bits (b, &pos, bits);
			last = LIT;
		} else {
			if (last == LIT) {
				last = get_bits (b, &pos, 1) ? UP : LEFT;
			} else {
				last = last == LEFT ? UP : LEFT;
			}

			for (l = get_gamma (b, &pos); l && i < n; l --) {
				if (last == LEFT) {
					out [i] = i ? out [i - 1] : 0;
				} else {
					out [i] = i >= width ? out [i - width] : 0;
				}

				i ++;
			}
		}
	}

	if (memcmp (out, cells, n)) {
		die ("internal error, %s does not unpack", what);
	}

	free (out);
}

// ----------------------------------------------------------------------------
// PNG
// ----------------------------------------------------------------------------

#ifdef USE_PNG
	typedef struct {
		const byte *d;
		int n, p;                       // Size and position, bytes
		int hold, left;                 // Bits not used yet
		byte *out;
		int size, max;
	} Zip;

	static int zip_bits (Zip *z, int n) {
		int v;

		while (z->left < n) {
			if (z->p >= z->n) {
				die ("the PNG is cut");
			}

			z->hold |= z->d [z->p ++] << z->left;
			z->left += 8;
		}

		v = z->hold & ((1 << n) - 1);
		z->hold >>= n;
		z->left -= n;
		return v;
	}

	static void zip_out (Zip *z, int v) {
		if (z->size == z->max) {
			die ("the PNG is wrong");
		}

		z->out [z->size ++] = v;
	}

	typedef struct {
		int count [16], symbol [320];
	} Huff;

	static void huff_make (Huff *h, const byte *lens, int n) {
		int i, at [16];

		memset (h->count, 0, sizeof h->count);
		for (i = 0; i < n; i ++) {
			h->count [lens [i]] ++;
		}

		h->count [0] = 0;
		at [1] = 0;
		for (i = 1; i < 15; i ++) {
			at [i + 1] = at [i] + h->count [i];
		}

		for (i = 0; i < n; i ++) {
			if (lens [i]) {
				h->symbol [at [lens [i]] ++] = i;
			}
		}
	}

	static int huff_get (Zip *z, const Huff *h) {
		int i, code = 0, first = 0, index = 0;

		for (i = 1; i < 16; i ++) {
			code |= zip_bits (z, 1);
			if (code - first < h->count [i]) {
				return h->symbol [index + code - first];
			}

			index += h->count [i];
			first = (first + h->count [i]) << 1;
			code <<= 1;
		}

		die ("the PNG is wrong");
		return 0;
	}

	static void zip_block (Zip *z, const Huff *lit, const Huff *dist) {
		static const short len_base [] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
		static const short len_bits [] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
		static const short dist_base [] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
		int s, len, d;

		while ((s = huff_get (z, lit)) != 256) {
			if (s < 256) {
				zip_out (z, s);
			} else {
				if (s > 285) {
					die ("the PNG is wrong");
				}

				len = len_base [s - 257] + zip_bits (z, len_bits [s - 257]);
				s = huff_get (z, dist);
				if (s > 29) {
					die ("the PNG is wrong");
				}

				d = dist_base [s] + zip_bits (z, s < 4 ? 0 : (s - 2) >> 1);
				if (d > z->size) {
					die ("the PNG is wrong");
				}

				while (len --) {
					zip_out (z, z->out [z->size - d]);
				}
			}
		}
	}

	static void unzip (Zip *z) {
		static const byte order [] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
		Huff lit, dist;
		byte lens [320];
		int last, type, i, n, nl, nd, v;

		z->p = 2;                       // zlib header
		do {
			last = zip_bits (z, 1);
			type = zip_bits (z, 2);
			if (type == 0) {
				z->hold = z->left = 0;
				if (z->p + 4 > z->n) {
					die ("the PNG is cut");
				}

				n = z->d [z->p] | z->d [z->p + 1] << 8;
				z->p += 4;
				if (z->p + n > z->n) {
					die ("the PNG is cut");
				}

				while (n --) {
					zip_out (z, z->d [z->p ++]);
				}
			} else if (type == 1) {
				for (i = 0; i < 288; i ++) {
					lens [i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
				}

				huff_make (&lit, lens, 288);
				memset (lens, 5, 30);
				huff_make (&dist, lens, 30);
				zip_block (z, &lit, &dist);
			} else if (type == 2) {
				nl = zip_bits (z, 5) + 257;
				nd = zip_bits (z, 5) + 1;
				n = zip_bits (z, 4) + 4;
				memset (lens, 0, sizeof lens);
				for (i = 0; i < n; i ++) {
					lens [order [i]] = zip_bits (z, 3);
				}

				huff_make (&lit, lens, 19);
				memset (lens, 0, sizeof lens);
				for (i = 0; i < nl + nd; ) {
					v = huff_get (z, &lit);
					if (v < 16) {
						lens [i ++] = v;
					} else {
						n = v == 16 ? 3 + zip_bits (z, 2) : v == 17 ? 3 + zip_bits (z, 3) : 11 + zip_bits (z, 7);
						if ((v == 16 && i == 0) || i + n > nl + nd) {
							die ("the PNG is wrong");
						}

						v = v == 16 ? lens [i - 1] : 0;
						while (n --) {
							lens [i ++] = v;
						}
					}
				}

				huff_make (&lit, lens, nl);
				huff_make (&dist, lens + nl, nd);
				zip_block (z, &lit, &dist);
			} else {
				die ("the PNG is wrong");
			}
		} while (!last);
	}

	static int big_endian (const byte *d) {
		return d [0] << 24 | d [1] << 16 | d [2] << 8 | d [3];
	}

	// One byte per pixel, 1 = dark
	static byte *read_png (const char *fn, int *pw, int *ph) {
		int size, p, n, w = 0, h = 0, bits = 0, type = 0, lace = 0, ch, bpp, stride, x, y, i, a, b, c, q, pa, pb, pc, v, k;
		byte *d = read_file (fn, &size), *idat = need (size), *pal = NULL, *px, *line, *prev;
		Zip z;
		long lum;

		if (size < 8 || memcmp (d, "\x89PNG\r\n\x1a\n", 8)) {
			die ("%s is not a PNG", fn);
		}

		memset (&z, 0, sizeof z);
		for (p = 8; p + 12 <= size; p += n + 12) {
			n = big_endian (d + p);
			if (n < 0 || n > size - p - 12) {
				die ("%s is cut", fn);
			}

			if (!memcmp (d + p + 4, "IHDR", 4) && n >= 13) {
				w = big_endian (d + p + 8);
				h = big_endian (d + p + 12);
				bits = d [p + 16];
				type = d [p + 17];
				lace = d [p + 20];
			} else if (!memcmp (d + p + 4, "PLTE", 4)) {
				pal = need (768);
				memcpy (pal, d + p + 8, n < 768 ? n : 768);
			} else if (!memcmp (d + p + 4, "IDAT", 4)) {
				memcpy (idat + z.n, d + p + 8, n);
				z.n += n;
			}
		}

		if (w < 1 || h < 1 || w > 4096 || h > 4096) {
			die ("%s: 4096x4096 at most", fn);
		}

		if (lace) {
			die ("%s: interlaced PNGs are not supported", fn);
		}

		if (bits > 8) {
			die ("%s: 16 bit PNGs are not supported", fn);
		}

		ch = type == 2 ? 3 : type == 4 ? 2 : type == 6 ? 4 : 1;
		if (type == 3 && !pal) {
			die ("%s has no palette", fn);
		}

		bpp = ch * bits / 8;
		if (bpp < 1) {
			bpp = 1;
		}

		stride = (w * ch * bits + 7) / 8;
		z.d = idat;
		z.max = h * (stride + 1);
		z.out = need (z.max);
		unzip (&z);
		if (z.size < z.max) {
			die ("%s is cut", fn);
		}

		px = need (w * h);
		prev = need (stride);
		for (y = 0; y < h; y ++) {
			line = z.out + y * (stride + 1);
			k = *line ++;
			for (i = 0; i < stride; i ++) {
				a = i >= bpp ? line [i - bpp] : 0;
				b = prev [i];
				c = i >= bpp ? prev [i - bpp] : 0;
				if (k == 1) {
					line [i] += a;
				} else if (k == 2) {
					line [i] += b;
				} else if (k == 3) {
					line [i] += (a + b) / 2;
				} else if (k == 4) {
					q = a + b - c;
					pa = abs (q - a);
					pb = abs (q - b);
					pc = abs (q - c);
					line [i] += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
				}
			}

			prev = line;
			for (x = 0; x < w; x ++) {
				if (bits == 8) {
					v = line [x * ch];
				} else {
					v = line [x * bits / 8] >> (8 - bits - x * bits % 8) & ((1 << bits) - 1);
				}

				// Three times the brightness
				if (type == 3) {
					lum = pal [v * 3] + pal [v * 3 + 1] + pal [v * 3 + 2];
				} else if (ch < 3) {
					lum = 3L * v * 255 / ((1 << bits) - 1);
				} else {
					lum = line [x * ch] + line [x * ch + 1] + line [x * ch + 2];
				}

				px [y * w + x] = lum < 384;
			}
		}

		*pw = w;
		*ph = h;
		return px;
	}

	// ----------------------------------------------------------------------------
	// ZX81 characters
	// ----------------------------------------------------------------------------

	static byte char_pixels [64][8];
	static int char_first = 64;         // How many are known

	// Without a ROM, only the 11 block graphics are known
	static void charset (const char *rom) {
		int c, y, size;
		byte *d;

		if (rom) {
			d = read_file (rom, &size);
			if (size < 8192) {
				die ("the ROM should be 8K");
			}

			memcpy (char_pixels, d + 0x1e00, 512);
			char_first = 64;
			return;
		}

		char_first = 11;
		for (c = 0; c < 8; c ++) {
			for (y = 0; y < 8; y ++) {
				size = y < 4 ? c & 3 : c >> 2;
				char_pixels [c][y] = (size & 1 ? 0xf0 : 0) | (size & 2 ? 0x0f : 0);
			}
		}

		for (y = 0; y < 8; y ++) {
			c = y & 1 ? 0x55 : 0xaa;
			char_pixels [8][y] = c;
			char_pixels [9][y] = y < 4 ? 0 : c;
			char_pixels [10][y] = y < 4 ? c : 0;
		}
	}

	// Code of the character at x, y, or -1
	static int png_char (const byte *px, int w, int x, int y) {
		byte g [8];
		int i, j, c, inv;

		for (j = 0; j < 8; j ++) {
			g [j] = 0;
			for (i = 0; i < 8; i ++) {
				g [j] = g [j] << 1 | px [(y + j) * w + x + i];
			}
		}

		for (inv = 0; inv < 256; inv += 128) {
			for (c = 0; c < char_first; c ++) {
				if (!memcmp (g, char_pixels [c], 8)) {
					return c | inv;
				}
			}

			for (j = 0; j < 8; j ++) {
				g [j] = ~g [j];
			}
		}

		return -1;
	}

	static int hex_digit (int c) {
		c = toupper (c);
		return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
	}
#endif
