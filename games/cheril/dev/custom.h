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
	// Types 5 to 7 wander. They go on until there is something solid, or the border
	// of the room, and then they choose another direction, at random.
	// en_m = 0 up, 1 right, 2 down, 3 left
	void extra_enems_move (void) {
		#asm
				ld   a, (_en_ct)
				ld   hl, _en_mask
				and  (hl)
				ret  nz

				ld   a, (_en_m)
				and  3
				ld   (_en_m), a
				add  a, a
				ld   e, a
				ld   d, 0
				ld   hl, wander_dirs
				add  hl, de
				ld   a, (_en_x)
				add  a, (hl)
				ld   e, a
				inc  hl
				ld   a, (_en_y)
				add  a, (hl)
				ld   d, a

				// E, D = where to. The outer tiles of the room are not for them
				ld   a, e
				sub  4
				cp   49
				jr   nc, wander_turns
				ld   a, d
				sub  4
				cp   29
				jr   nc, wander_turns

				// Both corners. Sideways they are always at the start of a tile
				ld   a, e
				srl  a
				srl  a
				ld   c, a
				ld   a, d
				srl  a
				srl  a
				call attr_2
				bit  3, l
				jr   nz, wander_turns
				ld   a, e
				add  a, 3
				srl  a
				srl  a
				ld   c, a
				ld   a, d
				add  a, 3
				srl  a
				srl  a
				call attr_2
				bit  3, l
				jr   nz, wander_turns

				ld   a, e
				ld   (_en_x), a
				ld   a, d
				ld   (_en_y), a
				ret

			.wander_turns
				call _rand
				ld   a, l
				and  3
				ld   hl, _en_m
				cp   (hl)
				jr   z, wander_turns
				ld   (hl), a
				ret

			.wander_dirs
				defb 0, -1, 1, 0, 0, 1, -1, 0
		#endasm
	}
#endif

#ifdef ACTIVATE_SCRIPTING
	void do_extern_action (unsigned char n, unsigned char m) {
		// EXTERN n, m in the script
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
