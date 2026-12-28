// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// zx81.h
// Everything that knows about the machine: display, scroll, sprites, keys, text.
//
// - The room buffer is a valid display file: $76, then ROOM_ROWS x (32 cells + $76).
//   Scrolling = pointing D_FILE to buffer + 33 * cam_y.
// - Never use IX, IY, AF', I or R, and never move data through SP: the display
//   needs them, and NMIs push to the stack at any moment even with DI.
// - Never write a byte with bit 6 set in the room buffer. It would be executed.

unsigned char isrc;                     // +1 as soon as each picture ends
unsigned char print_inv;                // 0 = as is, 128 = inverted
unsigned char hud_text [HUD_W];
#if ROOM_W == 8
	unsigned char upd_n;
	unsigned char upd [UPD_MAX * 3];
	unsigned char hud_bg [HUD_W];
	unsigned int hud_adr;
#endif

#asm
		defc D_FILE  = 0x400C
		defc LAST_K  = 0x4025
		defc FRAMES  = 0x4034
		defc CDFLAG  = 0x403B

		// Plain constants: 'ld hl, (expression)' would read memory
		defc RB      = ROOM_BUFFER
	#if ROOM_W == 8
			defc SCR = RB + 1               // Full screens
	#else
			defc SCR = RB + 3 + 1
	#endif
		defc RROWS   = ROOM_ROWS
		defc RTILES  = ROOM_TILES
		defc HWIDTH  = HUD_W

		defs ROOM_W                         // A row of tile 0 above the room, for ult81
	._map_buff
		defs RTILES

		// ----------------------------------------------------------------------------
		// Display handler. It does the work of ROM 0x0229-0x028F, plus isrc ++.
		// Entered through IX, never called. VS_PAD makes vsync 1247 T, as in the ROM.
		//
		// Vsync also has to end when it does in the ROM, just after a hsync. The ULA counts
		// hsyncs from there to know which line of the characters it shows. If it ends just
		// before, there is one more, and every character has its first line at the bottom.

		defc VS_PAD  = 38

	._disp_top
		ld   hl, (FRAMES)
		dec  hl
		set  7, h
		ld   (FRAMES), hl
		ld   b, 2                            // 32 T
	.disp_wait
		djnz disp_wait
		nop
		call 0x02BB                          // KEYBOARD. Starts vsync
		ld   (LAST_K), hl
		ld   b, VS_PAD
	.disp_vsync
		djnz disp_vsync
		out  (0xFF), a                       // Ends vsync
		ld   hl, (D_FILE)
		set  7, h
		call 0x0292                          // Top margin: back to the game

	._disp_pic
		ld   a, r
		ld   bc, 0x1901
		ld   a, 0xF5
		call 0x02B5                          // 24 rows
		dec  hl
		ld   hl, _isrc
		inc  (hl)
		call 0x0292                          // Bottom margin: back to the game
		jp   _disp_top

#if ROOM_W == 8
		// ----------------------------------------------------------------------------
		// A = y, C = x (cells) -> HL = address. Uses A, DE.
		// The only place where the layout of the buffer is known.

	.cell_addr
		ld   l, a
		ld   h, 0
		ld   d, h
		ld   e, l
		add  hl, hl
		add  hl, hl
		add  hl, hl
		add  hl, hl
		add  hl, hl
		add  hl, de
		ld   e, c
		add  hl, de
		ld   de, RB + 1
		add  hl, de
		ret

		// HL = 16 codes, DE = address. HL += 16
	.put16
		ldi
		ldi
		ldi
		ldi
		ld   a, e
		add  a, 29
		ld   e, a
		jr   nc, put16_1
		inc  d
	.put16_1
		ldi
		ldi
		ldi
		ldi
		ld   a, e
		add  a, 29
		ld   e, a
		jr   nc, put16_2
		inc  d
	.put16_2
		ldi
		ldi
		ldi
		ldi
		ld   a, e
		add  a, 29
		ld   e, a
		jr   nc, put16_3
		inc  d
	.put16_3
		ldi
		ldi
		ldi
		ldi
		ret

		// HL = address, DE = 16 byte store. DE += 16
	.get16
		ldi
		ldi
		ldi
		ldi
		ld   bc, 29
		add  hl, bc
		ldi
		ldi
		ldi
		ldi
		ld   bc, 29
		add  hl, bc
		ldi
		ldi
		ldi
		ldi
		ld   bc, 29
		add  hl, bc
		ldi
		ldi
		ldi
		ldi
		ret
#endif

		// A * 16 -> HL
	.mul16
		ld   l, a
		ld   h, 0
		add  hl, hl
		add  hl, hl
		add  hl, hl
		add  hl, hl
		ret

#if ROOM_W == 8
		// Draw tile A at tile coordinates E = x, D = y
	.draw_tile
		push af
		ld   a, e
		add  a, a
		add  a, a
		ld   c, a
		ld   a, d
		add  a, a
		add  a, a
		call cell_addr
		pop  af
		push hl
		call mul16
		ld   de, _tileset
		add  hl, de
		pop  de
		jp   put16

	.set_dfile
		ld   a, (_cam_y)
		ld   c, 0
		call cell_addr
		dec  hl                             // the $76 before the first visible row
		ld   (D_FILE), hl
		ret
#endif

#endasm

#if ROOM_W == 8
// Fill the room buffer with A, build row ends, forget sprites, scroll to top
void __FASTCALL__ zx81_cls (unsigned char c) {
	#asm
			ld   c, l
			ld   hl, RB
			ld   (hl), 0x76
			inc  hl
			ld   e, RROWS
		.cls_row
			ld   b, 32
		.cls_cell
			ld   (hl), c
			inc  hl
			djnz cls_cell
			ld   (hl), 0x76
			inc  hl
			dec  e
			jr   nz, cls_row
			xor  a
			ld   (_cam_y), a
			call _zx81_forget
			jp   set_dfile
	#endasm
}

// Sprites and HUD have been overwritten: do not restore what was under them.
// Also drops pending tile changes.
void zx81_forget (void) {
	#asm
			xor  a
			ld   (_upd_n), a
			ld   hl, 0
			ld   (_hud_adr), hl
			ld   hl, _sprites + 3
			ld   de, 20
			ld   b, SPR_MAX
		.forget_loop
			ld   (hl), a
			inc  hl
			ld   (hl), a
			add  hl, de
			djnz forget_loop

		#ifdef PLAYER_CAN_FIRE
				ld   hl, _bullets
				ld   b, 8 * MAX_BULLETS
			.forget_bullets
				ld   (hl), a
				inc  hl
				djnz forget_bullets
		#endif
	#endasm
}
#endif

// Called once, in FAST mode, after zx81_cls
void zx81_init (void) {
	#asm
			ld   ix, _disp_pic
			ld   iy, 0x4000
			ld   hl, CDFLAG
			set  7, (hl)                    // SLOW
			set  6, (hl)
			push af
			push bc
			push de
			push hl
			jp   _disp_top                  // Comes back with NMIs running
	#endasm
}

// Wait for n pictures
void __FASTCALL__ zx81_wait (unsigned char n) {
	#asm
			ld   b, l
			ld   hl, _isrc
		.wait_1
			ld   a, (hl)
		.wait_2
			cp   (hl)
			jr   z, wait_2
			djnz wait_1
	#endasm
}

#if ROOM_W == 8
// One step of the display. Waits until STEP_FRAMES pictures have been shown since
// the last call AND a picture has just ended, then draws everything in the margin.
void zx81_update (void) {
	#ifdef ACTIVATE_SCRIPTING
		sc_direct = 0;
	#endif

	#asm
			ld   hl, _isrc
			ld   a, (hl)
			cp   STEP_FRAMES
			jr   c, upd_wait
		.upd_late
			cp   (hl)
			jr   z, upd_late
			jr   upd_go
		.upd_wait
			ld   a, (hl)
			cp   STEP_FRAMES
			jr   c, upd_wait
		.upd_go
			ld   (hl), 0

		._upd_begin
			// Restore HUD
			ld   de, (_hud_adr)
			ld   a, d
			or   a
			jr   z, rest_hud_done
			ld   hl, _hud_bg
			ld   bc, HWIDTH
			ldir
		.rest_hud_done

			// Restore bullets, from last to first
		#ifdef PLAYER_CAN_FIRE
				ld   hl, _bullets + 8 * MAX_BULLETS - 1
				ld   b, MAX_BULLETS
			.rest_bullets
				ld   c, (hl)
				dec  hl
				ld   d, (hl)
				dec  hl
				ld   e, (hl)
				ld   a, d
				or   a
				jr   z, rest_bullets_next
				ld   a, c
				ld   (de), a
				inc  hl
				ld   (hl), 0
				dec  hl
			.rest_bullets_next
				ld   de, -6
				add  hl, de
				djnz rest_bullets
		#endif

			// Restore sprites
			ld   hl, _sprites + 3
			ld   b, SPR_MAX
		.rest_loop
			push bc
			ld   e, (hl)
			inc  hl
			ld   d, (hl)
			inc  hl
			ld   a, d
			or   a
			jr   z, rest_skip
			call put16
			inc  hl
			inc  hl
			inc  hl
			jr   rest_next
		.rest_skip
			ld   de, 19
			add  hl, de
		.rest_next
			pop  bc
			djnz rest_loop

			// Tile changes
			ld   a, (_upd_n)
			or   a
			jr   z, tiles_done
			ld   b, a
			ld   hl, _upd
		.tiles_loop
			push bc
			ld   e, (hl)
			inc  hl
			ld   d, (hl)
			inc  hl
			ld   a, (hl)
			inc  hl
			push hl
			call draw_tile
			pop  hl
			pop  bc
			djnz tiles_loop
			xor  a
			ld   (_upd_n), a
		.tiles_done

			// Scroll
			call set_dfile

			// Sprites, from last to first: save what is behind, and draw. As one may be over
			// another, restoring goes from first to last. The player ends up on top.
			ld   hl, _sprites + 21 * (SPR_MAX - 1)
			ld   b, SPR_MAX
		.draw_loop
			push bc
			push hl
			ld   c, (hl)
			inc  hl
			ld   b, (hl)
			inc  hl
			ld   a, (hl)
			inc  hl
			inc  a
			jr   z, draw_hidden
			dec  a
			push af
			ld   a, b
			push hl
			call cell_addr
			ex   de, hl
			pop  hl
			ld   (hl), e
			inc  hl
			ld   (hl), d
			inc  hl
			push de
			ex   de, hl
			call get16
			pop  de
			pop  af
			call mul16
			ld   bc, _spriteset
			add  hl, bc
			call put16
			jr   draw_next
		.draw_hidden
			ld   (hl), a
			inc  hl
			ld   (hl), a
		.draw_next
			pop  hl
			ld   bc, -21
			add  hl, bc
			pop  bc
			djnz draw_loop

			// Bullets
		#ifdef PLAYER_CAN_FIRE
				ld   hl, _bullets
				ld   b, MAX_BULLETS
			.draw_bullets
				push bc
				ld   a, (hl)
				or   a
				jr   z, draw_bullets_none
				inc  hl
				ld   c, (hl)
				inc  hl
				ld   a, (hl)
				inc  hl
				inc  hl
				inc  hl
				push hl
				call cell_addr
				ex   de, hl
				pop  hl
				ld   (hl), e
				inc  hl
				ld   (hl), d
				inc  hl
				ld   a, (de)
				ld   (hl), a
				ld   a, BULLET_CHAR
				ld   (de), a
				inc  hl
				jr   draw_bullets_next
			.draw_bullets_none
				ld   de, 8
				add  hl, de
			.draw_bullets_next
				pop  bc
				djnz draw_bullets
		#endif

			// HUD, over everything. Restored first
			ld   a, (_cam_y)
			add  a, HUD_Y
			ld   c, HUD_X
			call cell_addr
			ld   (_hud_adr), hl
			push hl
			ld   de, _hud_bg
			ld   bc, HWIDTH
			ldir
			pop  de
			ld   hl, _hud_text
			ld   bc, HWIDTH
			ldir
		._upd_end
	#endasm
}

#ifdef ACTIVATE_SCRIPTING
	// Queue a tile change for the next zx81_update. PRINT TILE in the scripts
	void zx81_set_tile (unsigned char x, unsigned char y, unsigned char t) {
		#asm
				ld   hl, 2
				add  hl, sp
				ld   c, (hl)
				inc  hl
				inc  hl
				ld   d, (hl)
				inc  hl
				inc  hl
				ld   e, (hl)
				jp   set_tile_do
		#endasm
	}
#endif

#asm
		// Queue a tile change for the next zx81_update. E = x, D = y, C = tile
	.set_tile_do
	#ifdef ACTIVATE_SCRIPTING
			// The room has just been drawn, and there is nothing over it
			ld   a, (_sc_direct)
			or   a
			ld   a, c
			jp   nz, draw_tile
	#endif
		ld   a, (_upd_n)
		cp   UPD_MAX
		jr   nz, set_tile_room
		push bc
		push de
		call _zx81_update
		pop  de
		pop  bc
	.set_tile_room
		ld   hl, _upd_n
		ld   a, (hl)
		inc  (hl)
		ld   l, a
		add  a, a
		add  a, l
		ld   l, a
		ld   h, 0
		push de
		ld   de, _upd
		add  hl, de
		pop  de
		ld   (hl), e
		inc  hl
		ld   (hl), d
		inc  hl
		ld   (hl), c
		ret
#endasm
#endif

// Unpack room n_pant: tiles to map_buff, hotspot to hs_*, and enemies to enems as
// type, vertical, mask, x, y, end (tiles). Those which are not there are not touched.
void zx81_unpack_room (void) {
	#asm
			ld   hl, _rooms                 // Length of each room
			ld   de, _rooms + MAX_SCREENS
			ld   a, (_n_pant)
			or   a
			jr   z, room_found
			ld   b, a
		.room_find
			ld   a, (hl)
			inc  hl
			add  a, e
			ld   e, a
			jr   nc, room_find_1
			inc  d
		.room_find_1
			djnz room_find
		.room_found
			ld   hl, -ROOM_W
			ld   (ult_up), hl
			ld   hl, _map_buff + RTILES
			ld   (ult_end), hl
			ld   a, MAP_BITS_MARK
			ld   (ult_mark), a
			ex   de, hl
			ld   de, _map_buff
			call ult81_unpack

			ld   a, 0x40                    // Hotspot: type, 2 bits
			call ult_bits
			ld   (_hs_t), a
			or   a
			jr   z, room_no_hotspot
		#if ROOM_W == 8
				ld   a, 0x20                // x, 3
		#else
				ld   a, 0x10                // x, 4
		#endif
			call ult_bits
			ld   (_hs_x), a
			ld   a, 0x10                    // y, 4
			call ult_bits
			ld   (_hs_y), a
		.room_no_hotspot

			ld   a, 0x40                    // Enemies: how many, 2
			call ult_bits
			or   a
			ret  z
			ld   b, a
			ld   de, _enems
		.room_enem
			push bc
			ld   b, 6
			push hl
			ld   hl, room_enem_marks
		.room_enem_field
			ld   a, (hl)
			inc  hl
			ex   (sp), hl
			call ult_bits
			ex   (sp), hl
			ld   (de), a
			inc  de
			djnz room_enem_field
			pop  hl
		#ifdef ENABLE_DIAGONAL_ENEMS
				push hl                     // On both axes, there is another end
				ld   hl, -5
				add  hl, de
				bit  1, (hl)
				pop  hl
				jr   z, room_enem_straight
				ld   a, 0x10
				call ult_bits
				ld   (de), a
			.room_enem_straight
		#endif
			inc  de
			inc  de
			ld   a, c                       // Keep the bits not read yet
			pop  bc
			ld   c, a
			djnz room_enem
			ret

			// Type, vertical, mask, x, y, end: 3, 1, 2, 3 (4 in wide rooms), 4 and 4 bits
		.room_enem_marks
		#ifdef ENABLE_DIAGONAL_ENEMS
				defb 0x20, 0x40, 0x40       // The second one is 2 = both axes
		#else
				defb 0x20, 0x80, 0x40
		#endif
		#if ROOM_W == 8
				defb 0x20, 0x10, 0x10
		#else
				defb 0x10, 0x10, 0x10
		#endif
	#endasm
}

// Open the lock of the room
void zx81_no_lock (void) {
	#asm
			ld   hl, _map_buff
			ld   bc, RTILES
			ld   a, TILE_LOCK
			cpir
			ret  nz
			dec  hl
			ld   (hl), 0
	#endasm
}

#if ROOM_W == 8
// Draw map_buff, and get map_attr from it
void zx81_draw_room (void) {
	#asm
			xor  a
		.room_loop
			ld   (_gpit), a
			ld   e, a
			ld   d, 0
			ld   hl, _map_buff
			add  hl, de
			ld   c, (hl)
			ld   b, d
			ld   hl, _comportamiento_tiles
			add  hl, bc
			ld   a, (hl)
			ld   hl, _map_attr
			add  hl, de
			ld   (hl), a
			ld   a, e                       // y = gpit / 8, x = gpit % 8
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
			ld   a, (_gpit)
			inc  a
			cp   RTILES
			jr   nz, room_loop
	#endasm
}
#endif

// Show a full screen made by scr81
void __FASTCALL__ zx81_screen (unsigned char *s) {
	#asm
			push hl
			ld   l, 128
			call _zx81_cls                  // Row ends have to be there
			ld   hl, -33
			ld   (ult_up), hl
			ld   hl, SCR + 33 * 24
			ld   (ult_end), hl
			ld   a, 2                       // 7 bits
			ld   (ult_mark), a
			pop  hl
			ld   de, SCR
			call ult81_unpack
	#endasm
}

// en_* = enems [enit], and back
void enems_get (void) {
	#asm
			call enems_addr
			ld   de, _en_t
			ldir
	#endasm
}

void enems_put (void) {
	#asm
			call enems_addr
			ex   de, hl
			ld   hl, _en_t
			ldir
			ret

		.enems_addr
			ld   a, (_enit)
			add  a, a
			add  a, a
			add  a, a
			ld   c, a
			ld   b, 0
			ld   hl, _enems
			add  hl, bc
			ld   c, 8
	#endasm
}

// Print an ASCII string at cell x, y of the room buffer. Lower case is inverse video
void zx81_print (unsigned char x, unsigned char y, unsigned char *s) {
	_x = x; _y = y;
	#asm
			ld   hl, 2
			add  hl, sp
			ld   e, (hl)
			inc  hl
			ld   d, (hl)
			push de                         // s
			ld   a, (__x)
			ld   c, a
			ld   a, (__y)
			call cell_addr
			pop  de
		.print_loop
			ld   a, (de)
			or   a
			ret  z
			inc  de
			push hl
			push de
			call ascii2zx81
			pop  de
			pop  hl
			ld   (hl), a
			inc  hl
			jr   print_loop

		.ascii2zx81
			ld   c, 0
			cp   97
			jr   c, a2z_upper
			sub  32
			ld   c, 128
		.a2z_upper
			sub  32
			cp   33
			jr   c, a2z_symbol
			add  a, 5                       // 'A' - 32 = 33 -> 38
			jr   a2z_done
		.a2z_symbol
			ld   e, a
			ld   d, 0
			ld   hl, a2z_table
			add  hl, de
			ld   a, (hl)
		.a2z_done
			or   c
			ld   hl, _print_inv
			xor  (hl)
			ret

			// Space to @. # is the pound sign
		.a2z_table
			defb 0x00, 0x00, 0x0B, 0x0C, 0x0D, 0x00, 0x00, 0x0B
			defb 0x10, 0x11, 0x17, 0x15, 0x1A, 0x16, 0x1B, 0x18
			defb 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23
			defb 0x24, 0x25, 0x0E, 0x19, 0x13, 0x14, 0x12, 0x0F
			defb 0x00
	#endasm
}

// O, P, Q, A, M / 5, 8, 7, 6, 0 / SPACE and NEWLINE = fire. 0 = pressed
void pad_read (void) {
	#asm
			ld   e, 0xFF
			ld   b, 12
			ld   hl, pad_table
		.pad_loop
			ld   a, (hl)
			inc  hl
			in   a, ($FE)
			and  (hl)
			inc  hl
			jr   nz, pad_next
			ld   a, e
			and  (hl)
			ld   e, a
		.pad_next
			inc  hl
			djnz pad_loop
			ld   a, (_pad0)                 // 0 only if it is 0 now and was 1
			cpl
			or   e
			ld   (_pad_this_frame), a
			ld   a, e
			ld   (_pad0), a
			ret

		.pad_table
			defb 0xDF, 0x02, 255 - sp_LEFT    // O
			defb 0xDF, 0x01, 255 - sp_RIGHT   // P
			defb 0xFB, 0x01, 255 - sp_UP      // Q
			defb 0xFD, 0x01, 255 - sp_DOWN    // A
			defb 0x7F, 0x04, 255 - sp_FIRE    // M
			defb 0x7F, 0x01, 255 - sp_FIRE    // SPACE
			defb 0xBF, 0x01, 255 - sp_FIRE    // NEWLINE
			defb 0xF7, 0x10, 255 - sp_LEFT    // 5
			defb 0xEF, 0x04, 255 - sp_RIGHT   // 8
			defb 0xEF, 0x08, 255 - sp_UP      // 7
			defb 0xEF, 0x10, 255 - sp_DOWN    // 6
			defb 0xEF, 0x01, 255 - sp_FIRE    // 0
	#endasm
}

void wait_fire (void) {
	do { zx81_wait (1); pad_read (); } while ((pad0 & sp_FIRE) == 0);
	do { zx81_wait (1); pad_read (); } while (pad0 & sp_FIRE);
}

// Pseudo-random number, 0 to 255
unsigned char rand (void) {
	#asm
			ld   hl, (_seed)
			ld   a, h
			rra
			ld   a, l
			rra
			xor  h
			ld   h, a
			ld   a, l
			rra
			ld   a, h
			rra
			xor  l
			ld   l, a
			xor  h
			ld   h, a
			ld   (_seed), hl
			ld   l, h
			ld   h, 0
	#endasm
}

// Different in each game. Never 0
void srand_frames (void) {
	#asm
			ld   hl, (FRAMES)
			ld   a, l
			or   1
			ld   l, a
			ld   (_seed), hl
	#endasm
}
