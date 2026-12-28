// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// scripting.h
// What the scripts of MSC4 need. msc.h is made by msc4 from script/script.spt: the
// interpreter, with only what the script uses, the bytecode and the texts.

#include "msc.h"

#ifdef MSC_SCRIPT
	#if MSC_FLAGS > MAX_FLAGS
		#error The script uses more flags than MAX_FLAGS
	#endif
#endif

unsigned char hotspot_t;                // The last one got: 1 object, 2 key, 3 refill
unsigned char sc_killed;                // KILLED
unsigned char sc_pushed;                // A box has moved in this step...
unsigned char moved_tile;               // ... over this tile
unsigned char moved_x, moved_y;         // ... which is here
unsigned char sc_touch [MAX_ENEMS];     // Step in which each enemy touched the player
unsigned char sc_gpx, sc_gpy;

#define SC_ENTERING_GAME        0
#define SC_ENTERING_ANY         1
#define SC_PRESS_FIRE_AT_ANY    2
#define SC_GOT_SOMETHING        3
#define SC_KILLS_ENEMY          4
#define SC_SPECIAL_TILE         5
#define SC_TILE_PUSHED          7
#define SC_ENEMY_TOUCHED        8
#define SC_ENTERING_SCREEN      16
#define SC_PRESS_FIRE_AT_SCREEN 17

// Any of these closes a text box
#define SC_KEYS                 (sp_FIRE | BUTTON_SCRIPT)

#ifdef MSC_TEXT_WIDTH
	#define TB_W                (MSC_TEXT_WIDTH + 2)
	#define TB_X                ((32 - TB_W) / 2)

	#asm
			defc TBW     = TB_W
			defc TBX     = TB_X
	#endasm

	unsigned char tb_y;

	void sc_wait_keys (void) {
		do { zx81_wait (1); pad_read (); } while ((pad0 & SC_KEYS) != SC_KEYS);
	}

	// A text packed in 5 bits by msc4, over the room, until a key is pressed
	void __FASTCALL__ text_box (unsigned char *s) {
		#asm
				push hl
				call _zx81_update               // Everything in its place, and in the margin
				pop  hl
			#if ROOM_W == 8
					ld   a, (_cam_y)
					add  a, TEXT_BOX_Y
			#else
					ld   a, TEXT_BOX_Y
			#endif
				ld   (_tb_y), a
				ld   c, 0x80                    // No bits yet
				call tb_row
			.tb_line
				call tb_row
			.tb_char
				call tb_get5
				or   a
				jr   z, tb_escape
				cp   27
				jr   nc, tb_symbol
				add  a, 37                      // 1 to 26 = A to Z
			.tb_put
				ld   (de), a
				inc  de
				jr   tb_char
			.tb_symbol
				sub  27
				push hl
				push de
				ld   e, a
				ld   d, 0
				ld   hl, tb_symbols
			.tb_table
				add  hl, de
				ld   a, (hl)
				pop  de
				pop  hl
				jr   tb_put
			.tb_escape
				call tb_get5
				or   a
				jr   z, tb_end
				cp   31
				jr   z, tb_line
				push hl
				push de
				ld   e, a
				ld   d, 0
				ld   hl, a2z_table
				jr   tb_table

				// Comma, period, ?, ! (there is none) and space
			.tb_symbols
				defb 0x1A, 0x1B, 0x0F, 0x1B, 0x00

				// White row tb_y ++. DE = its first character. Keeps HL, C
			.tb_row
				push hl
				push bc
				ld   a, (_tb_y)
				ld   c, TBX
				call cell_addr
				ld   e, l
				ld   d, h
				ld   b, TBW
			.tb_row_loop
				ld   (hl), 0
				inc  hl
				djnz tb_row_loop
				ld   hl, _tb_y
				inc  (hl)
				inc  de
				pop  bc
				pop  hl
				ret

				// A = next 5 bits. HL, C = where we are
			.tb_get5
				ld   b, 5
				xor  a
			.tb_bit
				sla  c
				jr   nz, tb_bit_ok
				ld   c, (hl)
				inc  hl
				scf
				rl   c
			.tb_bit_ok
				rla
				djnz tb_bit
				ret

			.tb_end
				call tb_row
		#endasm

		sc_wait_keys ();
		do { zx81_wait (1); pad_read (); } while ((pad0 & SC_KEYS) == SC_KEYS);
		sc_wait_keys ();

		// The room again. The next zx81_update has what was under the sprites
		#asm
			#if ROOM_W == 8
					xor  a
			.tb_redraw
					push af
					ld   e, a
					ld   d, 0
					ld   hl, _map_buff
					add  hl, de
					ld   c, (hl)
					rrca
					rrca
					rrca
					and  31
					ld   d, a
					ld   a, e
					and  7
					ld   e, a
					ld   a, c
					call draw_tile
					pop  af
					inc  a
					cp   RTILES
					jr   nz, tb_redraw
			#endif
				call _zx81_update
		#endasm
	}
#endif

// Runs a section of the script, if it is there
void __FASTCALL__ script (unsigned char n) {
	#asm
			ld   a, l
			ld   (_script_n), a
	#endasm

	#ifdef MSC_MOVES_PLAYER
		sc_gpx = gpx;
		sc_gpy = gpy;
	#endif

	#asm
			call _script_do
	#endasm

	#ifdef MSC_MOVES_PLAYER
		if (gpx != sc_gpx) {
			player.x = gpx << 6;
		}

		if (gpy != sc_gpy) {
			player.y = gpy << 6;
		}
	#endif

	#ifdef MSC_HUD
		hud_dirty = 1;
	#endif
}

#ifdef MSC_ENTERING
	void script_entering (void) {
		player_frame ();
		sc_direct = 1;
		script (SC_ENTERING_ANY);
		script (SC_ENTERING_SCREEN + (n_pant << 1));
		sc_direct = 0;
	}
#endif

// In each step, when everything has moved
void script_step (void) {
	#ifdef MSC_TILE_PUSHED
		if (sc_pushed) {
			sc_pushed = 0;
			script (SC_TILE_PUSHED);
		}
	#endif

	#ifdef MSC_SPECIAL_TILE
		if (attr ((gpx + 2) >> 2, (gpy + 2) >> 2) & 128) {
			script (SC_SPECIAL_TILE);
		}
	#endif

	#ifdef MSC_PRESS_FIRE
		if ((pad_this_frame & BUTTON_SCRIPT) != BUTTON_SCRIPT) {
			script (SC_PRESS_FIRE_AT_ANY);
			script (SC_PRESS_FIRE_AT_SCREEN + (on_pant << 1));
		}
	#endif
}
