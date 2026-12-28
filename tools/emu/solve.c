/* MTE MK1_81
 * Copyleft 2026 by The Mojon Twins
 *
 * Can this game be won? Finds a way without losing any life, and plays it.
 *
 *   gcc -O3 -w -o solve solve.c z80.c
 *   ./solve zx81.rom ../../games/NAME [KEYS KEYS...] [hurt=N] [out=FILE]
 *
 * With - instead of the ROM there is no display: the game is started by hand, and the way
 * it finds is not played again as in a ZX81. Churrera '81 does this.
 *
 * Build the game first. It runs the compiled program, so it works with any option and with
 * your custom code. KEYS is what may be pressed, - is nothing. The default is to walk and
 * jump: - O P M OM PM. hurt lets it lose N lives between one event and the next.
 *
 * A state is every byte the game has written, but for the room buffer and the stack.
 * It goes breadth first until something happens (an object, a key, a lock, a refill, a
 * pick-up, a new flag of the script, the end), and starts again from there. Nothing is drawn, so it is fast.
 * It never goes back on what it took: if it gets stuck, it may be a real dead end for the
 * player too. Have a look.
 */
#include "z80.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int z80_nmi (Z80 *z);

static uint8_t mem[65536], base[65536], keys[8];
static Z80 z, z0;
static int nmi = 0, vs = 0;
static uint64_t T = 0, vstart = 0, frames = 0;

static uint8_t in_(uint16_t p) {
	if (p & 1) return 0xff;
	uint8_t v = 0x1f;
	for (int i = 0; i < 8; i++) if (!((p >> (8 + i)) & 1)) v &= ~keys[i];
	if (!nmi && !vs) { vs = 1; vstart = T; }
	return v | 0xe0;
}
static void out_(uint16_t p, uint8_t v) {
	if (!(p & 2)) nmi = 0;
	if (!(p & 1)) nmi = 1;
	if (vs) { vs = 0; if (T - vstart > 1000) frames++; }
}
static const char *rows[8] = {"\1ZXCV", "ASDFG", "QWERT", "12345", "09876", "POIUY", "!LKJH", "_.MNB"};
static void setkeys(const char *s) {
	memset(keys, 0, 8);
	for (; *s; s++) for (int r = 0; r < 8; r++) for (int b = 0; b < 5; b++) if (rows[r][b] == *s) keys[r] |= 1 << b;
}

/* Bytes written by the game, in the order they were first written */
static int32_t slot[65536];
static uint16_t adr[16384];
static int n_adr = 0, buf_lo;
static void wrote(uint16_t a, uint8_t v) {
	if (a < 0x4000 || a >= buf_lo || slot[a]) return;
	adr[n_adr++] = a;
	slot[a] = n_adr;
}

static int A_begin, A_end, A_wait, A_isrc, A_ending, A_over, A_updn, A_player, A_pant, A_flags, A_map, A_enems, A_main, A_init, A_flag;
static int rooms, tiles, nact, n_flags;
static const char *act[64];
static const struct { const char *n; int *a; } sym[] = {
	{"_UPD_BEGIN", &A_begin}, {"_UPD_END", &A_end}, {"UPD_WAIT", &A_wait}, {"_ISRC", &A_isrc}, {"_PLAYER", &A_player},
	{"_N_PANT", &A_pant}, {"_ROOM_FLAGS", &A_flags}, {"_MAP_BUFF", &A_map},
	{"_ENEMS", &A_enems}, {"_GAME_ENDING", &A_ending}, {"_GAME_OVER", &A_over}, {"_MAIN", &A_main}, {"_ZX81_INIT", &A_init},
	{"_UPD_N", &A_updn}, {"_FLAGS", &A_flag}};  /* The last two: only in normal rooms, and with a script */
#define N_SYM (int) (sizeof sym / sizeof *sym)
#define HOLD 2                  /* Steps each key is held */

static void no_updates(void) { if (A_updn) mem[A_updn] = 0; }
static void die(const char *m, const char *x) { fprintf(stderr, "solve: %s%s\n", m, x); exit(1); }

static void read_symbols(const char *game) {
	char fn[600], l[400], name[200];
	int v, rh = 0, rw = 8, w = 0, h = 0;
	snprintf(fn, sizeof fn, "%s/dev/game.map", game);
	FILE *f = fopen(fn, "r");
	if (!f) die("build the game first. No ", fn);
	while (fgets(l, sizeof l, f)) if (sscanf(l, "%199s = %x", name, &v) == 2) for (int i = 0; i < N_SYM; i++) {
		const char *a = name, *b = sym[i].n;
		while (*a && toupper(*a) == *b) a++, b++;
		if (!*a && !*b) *sym[i].a = v & 0xffff;
	}
	fclose(f);
	for (int i = 0; i < N_SYM - 2; i++) if (!*sym[i].a) die("this is not in game.map: ", sym[i].n);
	snprintf(fn, sizeof fn, "%s/dev/config.h", game);
	if (!(f = fopen(fn, "r"))) die("no ", fn);
	while (fgets(l, sizeof l, f)) if (sscanf(l, " #define %199s %d", name, &v) == 2) {
		if (!strcmp(name, "MAP_W")) w = v;
		if (!strcmp(name, "MAP_H")) h = v;
		if (!strcmp(name, "ROOM_H")) rh = v;
		if (!strcmp(name, "ROOM_W")) rw = v;
		if (!strcmp(name, "MAX_FLAGS")) n_flags = v;
	}
	fclose(f);
	if (!A_flag) n_flags = 0;
	rooms = w * h;
	tiles = rh * rw;
	buf_lo = 0x8000 - 192 - (rw == 8 ? 33 * rh * 4 + 1 : 2 * 796);
}

/* Is it the update of the main loop? Scripts call it too */
static int main_update(void) { return (mem[z.sp] | mem[(uint16_t)(z.sp + 1)] << 8) >= A_main; }

/* As in a ZX81, with its display */
static uint64_t hs;
static int no_rom;
static void boot(const char *rom, const char *game) {
	static const uint8_t b1[9] = {0xff, 0x80, 0xfc, 0x7f, 0, 0x80, 0, 0xfe, 0xff}, b2[4] = {0x76, 0x06, 0, 0x3e};
	char fn[600];
	memset(mem, 0, sizeof mem);
	FILE *f;
	no_rom = !strcmp(rom, "-");
	if (no_rom) memset(mem, 0xc9, 8192);    /* All of it, RET */
	else {
		f = fopen(rom, "rb");
		if (!f || fread(mem, 1, 8192, f) != 8192) die("can't read the ROM ", rom);
		fclose(f);
	}
	memcpy(mem + 8192, mem, 8192);
	memcpy(mem + 0x4000, b1, 9);
	memcpy(mem + 0x7ffc, b2, 4);
	snprintf(fn, sizeof fn, "%s/game.p", game);
	f = fopen(fn, "rb");
	if (!f || !fread(mem + 0x4009, 1, 16000, f)) die("can't read ", fn);
	fclose(f);
	memset(&z, 0, sizeof z);
	z80_reset(&z); z.mem = mem; z.in = in_; z.out = out_; z.rom_protect = 1;
	z.a = 0x0b; z.c = 0xff; z.d = 0x43; z.e = 0x99; z.h = 0xc3; z.l = 0x99; z.a_ = 0xe2; z.f_ = 0xa1; z.b_ = 0x81; z.c_ = 2; z.e_ = 0x2b;
	z.i = 0x1e; z.im = 1; z.r = 0xca; z.ix = 0x281; z.iy = 0x4000; z.sp = 0x7ffc; z.pc = 0x207;
	if (no_rom) z.pc = 16514;
	hs = 207; nmi = vs = 0; T = vstart = frames = 0;
}
static void tick(void) {
	int t;
	if (nmi && z.halted) { if (T < hs) T = hs; t = 0; } else t = z80_step(&z);
	T += t;
	if (!nmi && z.iff1 && !(z.r & 0x40)) { int q = z80_interrupt(&z, 0xff); if (q) { T += q; hs = T + 207 - 13; } }
	if (T >= hs) { while (hs <= T) hs += 207; if (nmi) T += z80_nmi(&z); }
}
/* Up to the first step, pressing M in the title */
static void start_game(void) {
	if (no_rom) {
		for (long i = 0; z.pc != A_begin || !main_update(); i++) {
			if (i > 20000000) die("the game does not start with M", "");
			z.halted = 0;
			if (z.pc == A_wait) mem[A_isrc] = 3;
			else if (z.pc == A_begin) { no_updates(); z.pc = A_end; continue; }
			else if (z.pc == A_init) z.pc = 0;      /* It turns the display on. Here, a RET */
			setkeys(i / 50000 & 1 ? "M" : "");
			if ((i & 255) == 255) mem[A_isrc]++;
			z80_step(&z);
		}
		return;
	}
	while (z.halted || z.pc != A_begin || !main_update()) {
		if (frames > 900) die("the game does not start with M", "");
		setkeys((frames >= 120 && frames <= 126) || (frames > 200 && frames & 8) ? "M" : "");
		tick();
	}
}

/* One step of the game, from the moment it would draw to the next one. 0 = game over, 2 = won */
static int step(const char *k) {
	setkeys(k);
	no_updates();
	z.pc = A_end;
	for (long i = 0; i < 4000000; i++) {
		z.halted = 0;
		if (z.pc == A_wait) mem[A_isrc] = 3;
		else if (z.pc == A_begin) {
			if (main_update()) return 1;
			no_updates();
			z.pc = A_end;
		}
		if (i > 40000) setkeys(i / 10000 & 1 ? "M" : "");   /* A text box: press and release */
		if (z.pc == A_ending) return 2;
		if (z.pc == A_over) return 0;
		if ((i & 255) == 255) mem[A_isrc]++;
		z80_step(&z);
	}
	fprintf(stderr, "solve: the game hangs at %04x\n", z.pc);
	exit(2);
}

typedef struct { uint32_t from; uint16_t n; uint8_t a; uint8_t *v; } State;
static State *st;
static uint32_t n_st, max_st;
static uint64_t *hash;
static uint32_t hmask;
#define PIECE ((size_t) 64 << 20)
static uint8_t *pool[64];       /* The states, in pieces: up to 4 GB */
static int piece;
static size_t used;

static int save(State *s) {
	if (used + n_adr > PIECE) {
		if (piece == 63 || (!pool[piece + 1] && !(pool[piece + 1] = malloc(PIECE)))) return 0;
		piece++;
		used = 0;
	}
	s->n = n_adr;
	s->v = pool[piece] + used;
	used += n_adr;
	for (int i = 0; i < n_adr; i++) s->v[i] = mem[adr[i]];
	return 1;
}
static void load(const State *s) {
	int i = 0;
	for (; i < s->n; i++) mem[adr[i]] = s->v[i];
	for (; i < n_adr; i++) mem[adr[i]] = base[adr[i]];
	z = z0;
	z.mem = mem;
}
static int s16(int a) { return (int16_t)(mem[a] | mem[a + 1] << 8); }

static uint64_t mix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdull; }
static uint64_t alike(void) {
	int p = A_player;
	uint64_t h = 1;
	h = mix(h, mem[A_pant]);
	h = mix(h, s16(p) >> 6);
	h = mix(h, s16(p + 2) >> 6);
	h = mix(h, (s16(p + 4) > 0) - (s16(p + 4) < 0) + 1);
	h = mix(h, (s16(p + 6) + 528) / 32);
	h = mix(h, mem[p + 8] << 8 | mem[p + 9] >> 1);
	h = mix(h, mem[p + 11] << 8 | mem[p + 14]);
	for (int i = 0; i < 24; i += 8) {
		uint8_t *e = mem + A_enems + i;
		if (*e) h = mix(h, *e == 4 ? e[3] >> 2 << 12 | e[4] >> 2 << 4 | e[7] >> 7 | 2 : e[3] >> 3 << 12 | e[4] >> 3 << 4);
	}
	for (int i = 0; i < n_flags; i++) h = mix(h, mem[A_flag + i]);
	for (int i = 0; i < tiles; i++) h = mix(h, mem[A_map + i] == 14 ? i : 0);       /* Boxes */
	return h ? h : 1;
}
static int seen(uint64_t h) {
	uint32_t i = h & hmask;
	while (hash[i]) { if (hash[i] == h) return 1; i = (i + 1) & hmask; }
	hash[i] = h;
	return 0;
}
static int progress(void) {
	int n = mem[A_player + 15] + mem[A_player + 17];
	for (int i = 0; i < n_flags; i++) n += mem[A_flag + i] != 0;
	for (int i = 0; i < rooms; i++) n += (mem[A_flags + i] >> 3 & 1) + (mem[A_flags + i] >> 4 & 1);
	return n;
}

int main(int c, char **v) {
	static const char *normal[] = {"", "O", "P", "M", "OM", "PM"};
	const char *out = 0;
	int hurt = 0;
	if (c < 3) return fprintf(stderr, "solve ZX81.ROM|- GAME_FOLDER [KEYS KEYS...] [hurt=N] [out=FILE]\n"), 1;
	for (int i = 3; i < c; i++) {
		if (!strncmp(v[i], "hurt=", 5)) hurt = atoi(v[i] + 5);
		else if (!strncmp(v[i], "out=", 4)) out = v[i] + 4;
		else if (nact < 64) act[nact++] = !strcmp(v[i], "-") ? "" : v[i];
	}
	if (!nact) for (; nact < 6; nact++) act[nact] = normal[nact];
	read_symbols(v[2]);
	boot(v[1], v[2]);
	start_game();
	z0 = z;
	memcpy(base, mem, 65536);
	z.wr_hook = z0.wr_hook = wrote;

	max_st = 3000000;
	st = malloc(sizeof *st * (max_st + 1));
	hmask = (1 << 23) - 1;
	hash = malloc(8 * (size_t)(hmask + 1));
	pool[0] = malloc(PIECE);
	uint8_t *start = malloc(16384);
	if (!st || !hash || !pool[0] || !start) die("no memory", "");
	int start_n = 0, legs = 0, total = 0, won = 0;
	uint8_t *route = 0;

	while (!won) {
		memset(hash, 0, 8 * (size_t)(hmask + 1));
		used = 0; piece = 0; n_st = 1;
		State s0 = {0, start_n, 0, start};
		load(&s0);
		save(&st[0]);
		seen(alike());
		int before = progress(), life = mem[A_player + 14], full = 0;
		uint32_t found = 0;
		for (uint32_t q = 0; q < n_st && !found && !full; q++) for (int a = 0; a < nact && !found; a++) {
			load(&st[q]);
			int r = 1;
			for (int h = 0; h < HOLD && r == 1; h++) r = step(act[a]);
			if (r == 0) continue;
			if (r == 1 && mem[A_player + 14] + hurt < life) continue;
			if (r == 1 && seen(alike())) continue;
			st[n_st].from = q; st[n_st].a = a;
			if (!save(&st[n_st])) { full = 1; break; }
			if (r == 2) won = 1;
			if (r == 2 || progress() > before) found = n_st;
			if (++n_st == max_st) { full = 1; break; }
		}
		if (!found) {
			printf("NOT SOLVED%s. After %d events. Rooms within reach:", full ? ", too many states" : "", legs);
			char *in = calloc(rooms, 1);
			for (uint32_t q = 0; q < n_st; q++) if (slot[A_pant] && st[q].n >= slot[A_pant]) in[st[q].v[slot[A_pant] - 1]] = 1;
			for (int r = 0; r < rooms; r++) if (in[r]) printf(" %d", r);
			load(&s0);
			printf("\nObjects %d, keys %d, pick-ups %d, last in room %d\n", mem[A_player + 15], mem[A_player + 16], mem[A_player + 17], mem[A_pant]);
			return 4;
		}
		int n = 0;
		for (uint32_t q = found; q; q = st[q].from) n++;
		route = realloc(route, total + n);
		int k = total + n;
		for (uint32_t q = found; q; q = st[q].from) route[--k] = st[q].a;
		total += n;
		load(&st[found]);
		start_n = st[found].n;
		memcpy(start, st[found].v, start_n);
		legs++;
		printf("%5d steps, room %2d, objects %d, keys %d, life %d, %u states%s\n", total * HOLD, mem[A_pant], mem[A_player + 15],
			mem[A_player + 16], mem[A_player + 14], n_st, won ? ", won" : "");
		fflush(stdout);
	}

	if (no_rom) printf("Won in %d steps\n", total * HOLD);
	else {
	/* Now the real thing */
	boot(v[1], v[2]);
	start_game();
	uint64_t f0 = frames, f1 = frames;
	int n = 0;
	for (;; tick()) {
		if (z.halted) continue;
		if (z.pc == A_begin && main_update()) { setkeys(n < total * HOLD ? act[route[n / HOLD]] : ""); n++; f1 = frames; }
		else if (frames > f1 + 100) setkeys(frames & 8 ? "M" : "");         /* A text box */
		if (z.pc == A_ending) break;
		if (z.pc == A_over || n > total * HOLD + 100) { printf("FAILED: it does not win when it is played with the display on\n"); return 5; }
	}
	printf("Won in %d steps, %d seconds. The same keys win in the emulator\n", n, (int)((frames - f0) / 50));
	}
	if (out) {
		FILE *f = fopen(out, "w");
		if (!f) die("can't write ", out);
		for (int i = 0; i < total * HOLD; i++) fprintf(f, "%s,", act[route[i / HOLD]]);
		fclose(f);
	}
	return 0;
}
