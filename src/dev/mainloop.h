// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// mainloop.h

void main (void) {
	zx81_cls (128);
	zx81_init ();

	while (1) {
		title_screen ();

		playing = 1;
		maincounter = 0;
		init_player ();
		for (gpit = 0; gpit < SPR_MAX; gpit ++) sprites [gpit].f = SPR_HIDDEN;

		#ifdef ENABLE_CUSTOM_CODE
			entering_game ();
		#endif

		draw_scr ();

		while (playing) {
			player_frame ();
			draw_hud ();

			#ifdef ENABLE_CUSTOM_CODE
				before_vsync ();
			#endif

			// Draw first, right after a picture. The rest takes as long as it takes.
			zx81_update ();

			maincounter ++;
			pad_read ();

			#ifdef PLAYER_MOVE_OVERRIDE
				if (player_move_override () == 0)
			#endif
			move ();

			flick_screen ();
			if (n_pant != on_pant) draw_scr (); else adjust_camera ();

			if (player.life == 0) playing = 0;
		}

		game_over ();
	}
}
