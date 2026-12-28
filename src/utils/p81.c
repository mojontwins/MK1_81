// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// p81.c
// Program to an autostarting .P file

#define TOOL "p81"
#include "common.h"

static const char *help =
	"Program (org 16514) to an autostarting .P file, checking that it fits in 16K.\n\n"
	"  p81 game.bin game.p config.h [STACK_SIZE]\n";

static byte out [0x4000];
static int at = 0x4009;                 // A .P file is the memory from here

static void put (int v) {
	out [at ++ - 0x4000] = v;
}

static void put_word (int v) {
	put (v & 255);
	put (v >> 8);
}

static void poke_word (int adr, int v) {
	out [adr - 0x4000] = v & 255;
	out [adr + 1 - 0x4000] = v >> 8;
}

int main (int argc, char **argv) {
	static const byte rand_usr [] = { 0xf9, 0xd4, 0x1d, 0x22, 0x21, 0x1d, 0x20, 0x7e, 0x8f, 1, 4, 0, 0, 0x76 };
	int size, i, stack, buf, buf_size, end, d_file, vars;
	byte *code;

	if (argc < 4) {
		fputs (help, stderr);
		return 1;
	}

	code = read_file (argv [1], &size);
	stack = argc > 4 ? atoi (argv [4]) : 192;
	buf_size = 33 * config_value (argv [3], "ROOM_H") * 4 + 1;
	if (config_default (argv [3], "ROOM_W", 8) != 8) {
		buf_size = 2 * (33 * 24 + 1 + 3);
	}

	buf = 0x8000 - stack - buf_size;
	end = 16514 + size;

	printf ("  %5d  system variables\n", 125);
	printf ("  %5d  program, assets and variables, ends at $%04X\n", size + 5, end - 1);
	printf ("  %5d  room buffer / display file, at $%04X\n", buf_size, buf);
	printf ("  %5d  stack\n", stack);
	if (end > buf) {
		die ("DOES NOT FIT, %d bytes too many", end - buf);
	}

	printf ("  %5d  free\n", buf - end);

	// 1 REM <code>
	// 2 RAND USR 16514
	at = 0x407d;
	put (0);
	put (1);
	put_word (size + 2);
	put (0xea);
	memcpy (out + at - 0x4000, code, size);
	at += size;
	put (0x76);
	put (0);
	put (2);
	put_word (sizeof rand_usr);
	for (i = 0; i < (int) sizeof rand_usr; i ++) {
		put (rand_usr [i]);
	}

	// Collapsed screen: it only has to survive until the program starts
	d_file = at;
	for (i = 0; i < 25; i ++) {
		put (0x76);
	}

	vars = at;
	put (0x80);

	// System variables
	poke_word (0x400a, 1);              // E_PPC
	poke_word (0x400c, d_file);
	poke_word (0x400e, d_file + 1);     // DF_CC
	poke_word (0x4010, vars);
	poke_word (0x4014, vars + 1);       // E_LINE
	poke_word (0x4016, vars + 5);       // CH_ADD
	poke_word (0x401a, vars + 6);       // STKBOT
	poke_word (0x401c, vars + 6);       // STKEND
	poke_word (0x401f, 0x405d);         // MEM
	poke_word (0x4022, 0x0002);         // DF_SZ
	poke_word (0x4025, 0xffff);         // LAST_K
	poke_word (0x4027, 0x37ff);         // Debounce, MARGIN
	poke_word (0x4029, 0x407d);         // NXTLIN: autostart
	poke_word (0x4034, 0xffff);         // FRAMES
	poke_word (0x4039, 0x1821);         // S_POSN
	out [0x3b] = 0x40;                  // CDFLAG

	write_file (argv [2], out + 9, at - 0x4009);
	printf ("Output: %s\n", argv [2]);
	return 0;
}
