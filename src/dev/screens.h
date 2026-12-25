// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// screens.h
// Yours: title, ending and game over.

void title_screen (void) {
	zx81_screen (scr_title);
	wait_fire ();
}

void game_ending (void) {
	zx81_screen (scr_ending);
	wait_fire ();
}

void game_over (void) {
	zx81_cls (128);
	print_inv = 128;
	zx81_print (11, 11, "GAME OVER");
	print_inv = 0;
	wait_fire ();
}
