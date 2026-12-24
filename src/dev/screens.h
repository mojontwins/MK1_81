// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// screens.h
// Yours: title and game over.

void title_screen (void) {
	zx81_cls (128);
	print_inv = 128;
	zx81_print (13, 7, "MK1.81");
	zx81_print (8, 10, "16K BLISS IN B/W");
	zx81_print (6, 15, "PRESS JUMP TO START");
	print_inv = 0;
	wait_fire ();
}

void game_over (void) {
	zx81_cls (128);
	print_inv = 128;
	zx81_print (11, 11, "GAME OVER");
	print_inv = 0;
	wait_fire ();
}
