// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// Do not write to the room buffer from here. Use set_map_tile (x, y, tile, behaviour),
// which draws it at the right time.

#ifdef PLAYER_MOVE_OVERRIDE
	unsigned char player_move_override (void) {
		// Return 1 if call to `move` should be skipped.
		return 0;
	}
#endif

#ifdef PLAYER_CUSTOM_FRAME
	unsigned char player_custom_frame (void) {
		// Return a cell of the spriteset
		return 0;
	}
#endif

#ifdef ENABLE_CUSTOM_ENEMS
	void extra_enems_move (void) {
		// Enemies of type 5 to 7. Move en_x, en_y (cells). en_1, en_2 are its limits.
		// en_m is yours. It is drawn with cells 6 + 2 * type of the spriteset:
		// 16 and 17, 18 and 19, 20 and 21. The one for killed enemies is then 22.
	}
#endif

#ifdef ENABLE_CUSTOM_CODE
	void entering_game (void) {
		// Before the first room
	}

	void entering_screen (void) {
		// Each time a room has been drawn
		// The exit is open when you have all the coins
		if (n_pant == SCR_FIN && player.objs == PLAYER_NUM_OBJETOS) {
			set_map_tile (3, 8, 0, 0);
			set_map_tile (3, 9, 0, 0);
			set_map_tile (3, 10, 0, 0);
		}
	}

	void before_vsync (void) {
		// Every step, before it is drawn
	}

	void player_was_hit (void) {
		// The player has just lost life
	}
#endif
