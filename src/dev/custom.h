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

#ifdef ENABLE_CUSTOM_CODE
	void entering_game (void) {
		// Before the first room
	}

	void entering_screen (void) {
		// Each time a room has been drawn
	}

	void before_vsync (void) {
		// Every step, before it is drawn
	}

	void player_was_hit (void) {
		// The player has just lost life
	}
#endif
