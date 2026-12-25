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
		srand_frames ();
		success = 0;
		hud_dirty = 1;
		for (gpit = 0; gpit < MAX_SCREENS; gpit ++) {
			room_flags [gpit] = 0;
			#ifdef ENABLE_PICKUPS
				room_pickups [gpit] = 0;
			#endif
		}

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

			#ifdef PLAYER_CAN_FIRE
				bullets_move ();
			#endif

			enems_move ();
			hotspots_do ();

			#ifdef ENABLE_ANIMATED_TILES
				tilanims_do ();
			#endif

			flick_screen ();
			if (n_pant != on_pant) {
				draw_scr ();
			} else {
				adjust_camera ();
			}

			if (player.life == 0) {
				playing = 0;
			} else if (win_condition ()) {
				playing = 0;
				success = 1;
			}
		}

		if (success) {
			game_ending ();
		} else {
			game_over ();
		}
	}
}
