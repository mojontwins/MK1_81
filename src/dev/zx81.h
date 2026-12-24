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
unsigned char upd_n;
unsigned char upd [UPD_MAX * 3];
unsigned char hud_text [HUD_W];
unsigned char hud_bg [HUD_W];
unsigned int hud_adr;

#asm
	defc D_FILE  = 0x400C
	defc LAST_K  = 0x4025
	defc FRAMES  = 0x4034
	defc CDFLAG  = 0x403B

	// Plain constants: 'ld hl, (expression)' would read memory
	defc RB      = ROOM_BUFFER
	defc RROWS   = ROOM_ROWS
	defc RTILES  = ROOM_TILES

// ----------------------------------------------------------------------------
// Display handler. It does the work of ROM 0x0229-0x028F, plus isrc ++.
// Entered through IX, never called. VS_PAD makes vsync 1247 T, as in the ROM.

	defc VS_PAD  = 38

._disp_top
	ld   hl, (FRAMES)
	dec  hl
	set  7, h
	ld   (FRAMES), hl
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

// A * 16 -> HL
.mul16
	ld   l, a
	ld   h, 0
	add  hl, hl
	add  hl, hl
	add  hl, hl
	add  hl, hl
	ret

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
#endasm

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
	#endasm
}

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

// One step of the display. Waits until STEP_FRAMES pictures have been shown since
// the last call AND a picture has just ended, then draws everything in the margin.
void zx81_update (void) {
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

	// Restore HUD
		ld   de, (_hud_adr)
		ld   a, d
		or   a
		jr   z, rest_hud_done
		ld   hl, _hud_bg
		ld   bc, HUD_W
		ldir
	.rest_hud_done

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

	// Save behind HUD
		ld   a, (_cam_y)
		add  a, LIFE_Y
		ld   c, LIFE_X
		call cell_addr
		ld   (_hud_adr), hl
		ld   de, _hud_bg
		ld   bc, HUD_W
		ldir

	// Save behind sprites
		ld   hl, _sprites
		ld   b, SPR_MAX
	.save_loop
		push bc
		ld   c, (hl)
		inc  hl
		ld   b, (hl)
		inc  hl
		ld   a, (hl)
		inc  hl
		inc  a
		jr   z, save_hidden
		push hl
		ld   a, b
		call cell_addr
		ex   de, hl
		pop  hl
		ld   (hl), e
		inc  hl
		ld   (hl), d
		inc  hl
		ex   de, hl
		call get16
		ex   de, hl
		jr   save_next
	.save_hidden
		ld   (hl), a
		inc  hl
		ld   (hl), a
		ld   de, 17
		add  hl, de
	.save_next
		pop  bc
		djnz save_loop

	// Draw sprites. The first one, the player, ends up on top
		ld   hl, _sprites + 21 * (SPR_MAX - 1) + 2
		ld   b, SPR_MAX
	.draw_loop
		push bc
		push hl
		ld   a, (hl)
		inc  hl
		ld   e, (hl)
		inc  hl
		ld   d, (hl)
		ld   c, a
		ld   a, d
		or   a
		jr   z, draw_next
		push de
		ld   a, c
		call mul16
		ld   de, _spriteset
		add  hl, de
		pop  de
		call put16
	.draw_next
		pop  hl
		ld   de, -21
		add  hl, de
		pop  bc
		djnz draw_loop

	// Draw HUD
		ld   hl, _hud_text
		ld   de, (_hud_adr)
		ld   bc, HUD_W
		ldir
	._upd_end
	#endasm
}

// Queue a tile change for the next zx81_update
void zx81_set_tile (unsigned char x, unsigned char y, unsigned char t) {
	if (upd_n == UPD_MAX) zx81_update ();
	rda = upd_n * 3;
	upd [rda] = x;
	upd [rda + 1] = y;
	upd [rda + 2] = t;
	upd_n ++;
}

// Decode room n_pant (RLE53: nnnttttt, index of offsets first) into map_buff and
// map_attr, and draw it. See utils/map81.py
void zx81_draw_room (void) {
	#asm
		xor  a
		ld   (_gpit), a
		ld   hl, (_n_pant)
		ld   h, 0
		add  hl, hl
		ld   de, _mapa
		add  hl, de
		ld   e, (hl)
		inc  hl
		ld   d, (hl)
		ld   hl, _mapa
		add  hl, de
	.room_loop
		ld   a, (hl)
		inc  hl
		push hl
		ld   c, a
		and  31
		ld   (__t), a
		ld   a, c
		rlca
		rlca
		rlca
		and  7
		inc  a
		ld   b, a
	.room_run
		push bc
		ld   a, (_gpit)
		ld   e, a
		inc  a
		ld   (_gpit), a
		ld   d, 0
		ld   hl, _map_buff
		add  hl, de
		ld   a, (__t)
		ld   (hl), a
		ld   c, a
		ld   b, 0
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
		ld   a, (__t)
		call draw_tile
		pop  bc
		djnz room_run
		pop  hl
		ld   a, (_gpit)
		cp   RTILES
		jr   c, room_loop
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
