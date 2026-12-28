// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// zx81_wide.h
// Display for rooms wider than the screen (ROOM_W 15 or 16), instead of part of zx81.h.
//
// - There are two pictures, two display files of 32 x 24. One is shown. In each step,
//   what the camera sees is drawn whole in the other one, from map_buff, and then
//   D_FILE changes. Nothing has to be restored, and the size of the room is not a matter.
//   There are 3 more bytes before each one, as drawing the map may go over them.
// - Never write a byte with bit 6 set in a picture. It would be executed.
//
// zx81_cls, zx81_print and zx81_screen write in the picture shown.

#asm
		defc PIC_1   = RB + 3
		defc PIC_2   = RB + 3 + PIC_BYTES

	.pic_shown
		defw PIC_1
	.pic_hidden
		defw PIC_2
	.pic_wait                               // 1: the hidden one may still be on the TV
		defb 0

		// A = y, C = x (cells of the screen) -> HL = address in the picture shown,
		// or in the hidden one. Uses A, DE.
	.cell_addr
		call pic_offset
		ld   de, (pic_shown)
		add  hl, de
		ret
	.hidden_addr
		call pic_offset
		ld   de, (pic_hidden)
		add  hl, de
		ret
	.pic_offset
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
		inc  hl
		ret

		// A = A * ROOM_W. Keeps the rest
	.mul_w
	#if ROOM_W == 15
			push bc
			ld   b, a
	#endif
		add  a, a
		add  a, a
		add  a, a
		add  a, a
	#if ROOM_W == 15
			sub  b
			pop  bc
	#endif
		ret
#endasm

// Fill both pictures with A, build row ends, show the first one
void __FASTCALL__ zx81_cls (unsigned char c) {
	#asm
			ld   c, l
			ld   hl, RB
			ld   d, 2
		.cls_pic
			inc  hl
			inc  hl
			inc  hl
			ld   (hl), 0x76
			inc  hl
			ld   e, 24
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
			dec  d
			jr   nz, cls_pic
			ld   hl, PIC_2
			ld   (pic_hidden), hl
			ld   hl, PIC_1
			ld   (pic_shown), hl
			ld   (D_FILE), hl
			xor  a
			ld   (_isrc), a
			inc  a
			ld   (pic_wait), a
			jp   _zx81_forget
	#endasm
}

// No bullets
void zx81_forget (void) {
	#ifdef PLAYER_CAN_FIRE
		#asm
				ld   hl, _bullets
				ld   b, 8 * MAX_BULLETS
				xor  a
			.forget_bullets
				ld   (hl), a
				inc  hl
				djnz forget_bullets
		#endasm
	#endif
}

// One step of the display. Draws the hidden picture, and shows it when STEP_FRAMES
// pictures have been shown since the last call.
void zx81_update (void) {
	#asm
			ld   a, (pic_wait)
			or   a
			jr   z, _upd_begin
			ld   hl, _isrc
		.upd_busy
			ld   a, (hl)
			or   a
			jr   z, upd_busy

		._upd_begin
			// The map goes by rows of tiles, from the last one up. When the camera is not at
			// the left of a tile, the first ones go over the end of the row above and its $76.
			// It is drawn later, and all the $76 are written in the end.
			ld   a, (_cam_x)
			ld   c, a
			and  3
			ld   (map_ox), a
			srl  c
			srl  c
			ld   a, (_cam_y)
			add  a, 23
			ld   b, a
			srl  a
			srl  a
			call mul_w
			add  a, c
			ld   e, a
			ld   d, 0
			ld   hl, _map_buff
			add  hl, de
			ld   (map_row), hl

			ld   hl, (pic_hidden)
			ld   de, 33 * 24 + 1
			add  hl, de
			ld   a, (map_ox)
			ld   e, a
			ld   d, 0
			or   a
			sbc  hl, de
			ld   (map_dest), hl

			ld   a, b
			and  3
			inc  a                          // Lines of the last row of tiles
			ld   b, 24                      // Lines to go
		.map_strip
			ld   (map_lines), a
			ld   c, a
			ld   a, b
			sub  c
			push af                         // Those left for the next ones
			ld   l, 0                       // Lines to skip: only in the first one
			jr   nz, map_strip_whole
			ld   a, 4
			sub  c
			ld   l, a
		.map_strip_whole
			ld   h, 0
			add  hl, hl
			add  hl, hl
			ld   de, _tileset
			add  hl, de
			ld   (map_src + 1), hl

			ld   hl, (map_dest)
			ld   de, -33
			ld   b, c
		.map_strip_up
			add  hl, de
			djnz map_strip_up
			ld   (map_dest), hl

			ld   a, 4                       // Where to jump: 4 - lines, 15 bytes each
			sub  c
			ld   c, a
			add  a, a
			add  a, a
			add  a, a
			add  a, a
			sub  c
			ld   c, a
			ld   b, 0
			ld   hl, map_tile_1
			add  hl, bc
			ld   (map_jump + 1), hl

			ld   de, (map_dest)
			exx
			ld   hl, (map_row)
			ld   b, 8
		.map_tiles
			ld   a, (hl)
			inc  hl
			exx
			add  a, a
			add  a, a
			add  a, a
			ld   l, a
			ld   h, 0
			add  hl, hl
		.map_src
			ld   bc, 0                      // tileset + 4 * lines to skip
			add  hl, bc
			push de
		.map_jump
			jp   0
		.map_tile_1
			ldi
			ldi
			ldi
			ldi
			ld   a, e
			add  a, 29
			ld   e, a
			jr   nc, map_tile_2
			inc  d
		.map_tile_2
			ldi
			ldi
			ldi
			ldi
			ld   a, e
			add  a, 29
			ld   e, a
			jr   nc, map_tile_3
			inc  d
		.map_tile_3
			ldi
			ldi
			ldi
			ldi
			ld   a, e
			add  a, 29
			ld   e, a
			jr   nc, map_tile_4
			inc  d
		.map_tile_4
			ldi
			ldi
			ldi
			ldi
			pop  de
			inc  de
			inc  de
			inc  de
			inc  de
			exx
			djnz map_tiles
			ld   a, (hl)
			exx

			ld   bc, (map_ox)               // What is seen of the last column
			inc  c
			dec  c
			jr   z, map_strip_done
			add  a, a
			add  a, a
			add  a, a
			ld   l, a
			ld   h, 0
			add  hl, hl
			ld   bc, (map_src + 1)
			add  hl, bc
			ld   a, (map_lines)
		.map_last
			push hl
			push de
			ld   bc, (map_ox)
			ldir
			pop  hl
			ld   c, 33
			add  hl, bc
			ex   de, hl
			pop  hl
			ld   c, 4
			add  hl, bc
			dec  a
			jr   nz, map_last
		.map_strip_done

			ld   hl, (map_row)
			ld   bc, -ROOM_W
			add  hl, bc
			ld   (map_row), hl
			pop  af
			jr   z, map_done
			ld   b, a
			cp   4
			jp   c, map_strip
			ld   a, 4
			jp   map_strip
		.map_done

			ld   hl, (pic_hidden)
			ld   de, 33
			ld   b, 25
		.map_ends
			ld   (hl), 0x76
			add  hl, de
			djnz map_ends

			// Sprites, from last to first. The player ends up on top
			ld   hl, _sprites + SPR_SIZE * (SPR_MAX - 1)
			ld   b, SPR_MAX
		.draw_loop
			push bc
			push hl
			ld   c, (hl)
			inc  hl
			ld   b, (hl)
			inc  hl
			ld   a, (hl)
			inc  a
			jr   z, draw_next               // Hidden
			dec  a
			call mul16
			ld   de, _spriteset
			add  hl, de
			ld   a, (_cam_y)
			ld   e, a
			ld   a, b
			sub  e
			ld   b, a                       // Row
			ld   a, (_cam_x)
			ld   e, a
			ld   a, c
			sub  e
			ld   c, a                       // Column
			ld   e, 4                       // How many columns
			cp   29
			jr   c, draw_clipped
			cp   32
			jr   c, draw_right
			cp   -3
			jr   c, draw_next
			add  a, e                       // By the left. HL += 4 - columns
			ld   d, a
			ld   a, e
			sub  d
			ld   e, a
			ld   a, d
			ld   d, 0
			add  hl, de
			ld   e, a
			ld   c, d
			jr   draw_clipped
		.draw_right
			ld   a, 32
			sub  c
			ld   e, a
		.draw_clipped
			ld   a, e
			ld   (spr_w), a
			push hl
			ld   a, b                       // It may be from -3
			add  a, 31
			call hidden_addr
			ld   de, -33 * 31
			add  hl, de
			ex   de, hl
			pop  hl
			ld   c, 4
		.draw_rows
			ld   a, b
			cp   24
			push bc
			push hl
			push de
			jr   nc, draw_row_out
			ld   bc, (spr_w)
			ldir
		.draw_row_out
			pop  hl
			ld   bc, 33
			add  hl, bc
			ex   de, hl
			pop  hl
			ld   c, 4
			add  hl, bc
			pop  bc
			inc  b
			dec  c
			jr   nz, draw_rows
		.draw_next
			pop  hl
			ld   bc, -SPR_SIZE
			add  hl, bc
			pop  bc
			djnz draw_loop

		#ifdef PLAYER_CAN_FIRE
				ld   hl, _bullets
				ld   b, MAX_BULLETS
			.draw_bullets
				push hl
				ld   a, (hl)
				or   a
				jr   z, draw_bullets_next
				inc  hl
				ld   a, (_cam_x)
				ld   e, a
				ld   a, (hl)
				sub  e
				cp   32
				jr   nc, draw_bullets_next
				ld   c, a
				inc  hl
				ld   a, (_cam_y)
				ld   e, a
				ld   a, (hl)
				sub  e
				cp   24
				jr   nc, draw_bullets_next
				call hidden_addr
				ld   (hl), BULLET_CHAR
			.draw_bullets_next
				pop  hl
				ld   de, 8
				add  hl, de
				djnz draw_bullets
		#endif

			ld   a, HUD_Y
			ld   c, HUD_X
			call hidden_addr
			ex   de, hl
			ld   hl, _hud_text
			ld   bc, HWIDTH
			ldir
		._upd_end

			// Show it. If a picture has just ended, the next one is already the new one.
			// If not, the old one is still there until it ends.
			ld   de, (pic_shown)
			ld   bc, (pic_hidden)
			ld   hl, _isrc
			ld   a, (hl)
			cp   STEP_FRAMES
			ld   a, 1
			jr   nc, upd_show
		.upd_wait
			ld   a, (hl)
			cp   STEP_FRAMES
			jr   c, upd_wait
			xor  a
		.upd_show
			ld   (D_FILE), bc
			ld   (hl), 0
			ld   (pic_wait), a
			ld   (pic_shown), bc
			ld   (pic_hidden), de
			ret

		.map_row
			defw 0
		.map_ox                             // As a word
			defw 0
		.spr_w
			defw 0
		.map_dest
			defw 0
		.map_lines
			defb 0
	#endasm
}

#ifdef ACTIVATE_SCRIPTING
	// Draw a tile, and nothing else. PRINT TILE in the scripts
	void zx81_set_tile (unsigned char x, unsigned char y, unsigned char t) {
		#asm
				ld   hl, 2
				add  hl, sp
				ld   c, (hl)
				inc  hl
				inc  hl
				ld   a, (hl)
				inc  hl
				inc  hl
				call mul_w
				add  a, (hl)
				ld   e, a
				ld   d, 0
				ld   hl, _map_buff
				add  hl, de
				ld   (hl), c
		#endasm
	}
#endif

// Get map_attr from map_buff. The room is drawn in each step
void zx81_draw_room (void) {
	#asm
			ld   de, _map_buff
			ld   hl, _map_attr
			ld   b, 0 + ROOM_TILES
		.room_loop
			push hl
			ld   a, (de)
			inc  de
			ld   hl, _comportamiento_tiles
			add  a, l
			ld   l, a
			jr   nc, room_attr
			inc  h
		.room_attr
			ld   a, (hl)
			pop  hl
			ld   (hl), a
			inc  hl
			djnz room_loop
	#endasm
}
