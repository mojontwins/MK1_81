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

		#ifdef ACTIVATE_SCRIPTING
			script_result = sc_killed = sc_pushed = 0;
			for (gpit = 0; gpit < MAX_FLAGS; gpit ++) {
				flags [gpit] = 0;
			}

			#ifdef MSC_ENTERING_GAME
				script (SC_ENTERING_GAME);
			#endif

			#ifdef MSC_WARPS
				x_pant = n_pant % MAP_W;
				y_pant = n_pant / MAP_W;
			#endif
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

			#ifdef MSC_WARPS
				if (n_pant == on_pant)
			#endif
				flick_screen ();

			#ifdef ACTIVATE_SCRIPTING
				if (n_pant == on_pant) {
					script_step ();
				}
			#endif

			if (n_pant != on_pant) {
				#ifdef MSC_WARPS
					x_pant = n_pant % MAP_W;
					y_pant = n_pant / MAP_W;
				#endif
				draw_scr ();
			} else {
				adjust_camera ();
			}

			if (player.life == 0
			#ifdef ACTIVATE_SCRIPTING
					|| script_result == 2
			#endif
				) {
				playing = 0;
			} else if (win_condition ()
			#ifdef ACTIVATE_SCRIPTING
					|| script_result == 1
			#endif
				) {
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
