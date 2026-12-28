// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// engine.h
// Rooms, camera, player, enemies and hotspots.
// Movement, collision and a few more come from MK1 v3.2, with other sizes.

// In #asm, a value from config.h or definitions.h goes as 0 + VALUE: it may have
// parentheses, and then the assembler would take it as an address.

#asm
		// From MK1. A = cells to HL = 64ths of a cell. Keeps BC, DE
	.Ashl16_HL
		ld   l, 0
		ld   h, a
		srl  h
		rr   l
		srl  h
		rr   l
		ret

		// HL = room_flags [n_pant]. Keeps BC
	.room_flag
		ld   hl, (_n_pant)
		ld   h, 0
		ld   de, _room_flags
		add  hl, de
		ret
#endasm

// Behaviour at tile coordinates. Outside the room, 0
unsigned char attr (unsigned char x, unsigned char y) {
	#asm
			ld   hl, 2
			add  hl, sp
			ld   a, (hl)                    // y
			inc  hl
			inc  hl
			ld   c, (hl)                    // x

		.attr_2                             // From here, A = y, C = x. Keeps DE
			ld   hl, 0
			cp   ROOM_H
			ret  nc
		#if ROOM_W == 8
				add  a, a
				add  a, a
				add  a, a
		#else
				call mul_w
		#endif
			ld   b, a
			ld   a, c
			cp   ROOM_W
			ret  nc
			add  a, b
			ld   c, a
			ld   b, l
			ld   hl, _map_attr
			add  hl, bc
			ld   l, (hl)
			ld   h, b
	#endasm
}

// Change a tile, on screen (next step) and in the room
void set_map_tile (unsigned char x, unsigned char y, unsigned char t, unsigned char n) {
	#asm
			ld   hl, 2
			add  hl, sp
			ld   b, (hl)
			inc  hl
			inc  hl
			ld   c, (hl)
			inc  hl
			inc  hl
			ld   d, (hl)
			inc  hl
			inc  hl
			ld   e, (hl)

			// E = x, D = y, C = tile, B = behaviour
		.set_map_tile_do
			push de
			ld   a, d
		#if ROOM_W == 8
				add  a, a
				add  a, a
				add  a, a
		#else
				call mul_w
		#endif
			add  a, e
			ld   e, a
			ld   d, 0
			ld   hl, _map_buff
			add  hl, de
			ld   (hl), c
			ld   hl, _map_attr
			add  hl, de
			ld   (hl), b
			pop  de
		#if ROOM_W == 8
				jp   set_tile_do
		#else
				ret
		#endif

			// Nothing in cx1, cy1
		.clear_tile
			ld   a, (_cx1)
			ld   e, a
			ld   a, (_cy1)
			ld   d, a
			xor  a

			// Tile A at E = x, D = y, with its behaviour
		.put_tile
			ld   c, a
			ld   b, 0
			ld   hl, _comportamiento_tiles
			add  hl, bc
			ld   b, (hl)
			jr   set_map_tile_do

			// A = tile at cx1, cy1
		.get_tile
			ld   a, (_cy1)
		#if ROOM_W == 8
				add  a, a
				add  a, a
				add  a, a
		#else
				call mul_w
		#endif
			ld   hl, _cx1
			add  a, (hl)
			ld   e, a
			ld   d, 0
			ld   hl, _map_buff
			add  hl, de
			ld   a, (hl)
	#endasm
}

#if ROOM_W == 8
	void adjust_camera (void) {
		#asm
				ld   hl, _cam_y
				ld   b, CAM_SPEED
			.camera_loop
				ld   a, (_gpy)
				sub  (hl)
				jr   c, camera_up
				cp   CAM_TOP
				jr   c, camera_up
				cp   CAM_BOTTOM + 1
				jr   c, camera_next
				ld   a, (hl)
				cp   0 + MAX_CAM_Y
				jr   nc, camera_next
				inc  (hl)
				jr   camera_next
			.camera_up
				ld   a, (hl)
				or   a
				jr   z, camera_next
				dec  (hl)
			.camera_next
				djnz camera_loop
		#endasm
	}

	// Camera on the player, at once
	void reset_camera (void) {
		#asm
				ld   a, (_gpy)
				sub  CAM_TOP
				jr   nc, camera_not_top
				xor  a
			.camera_not_top
				cp   0 + MAX_CAM_Y
				jr   c, camera_set
				ld   a, 0 + MAX_CAM_Y
			.camera_set
				ld   (_cam_y), a
		#endasm
	}
#else
	void adjust_camera (void) {
		#asm
				ld   b, CAM_SPEED
			.camera_loop
				push bc
				ld   hl, _cam_y
				ld   a, (_gpy)
				ld   bc, CAM_TOP * 256 + CAM_BOTTOM + 1
				ld   d, 0 + MAX_CAM_Y
				call camera_axis
				ld   hl, _cam_x
				ld   a, (_gpx)
				ld   bc, CAM_LEFT * 256 + CAM_RIGHT + 1
				ld   d, MAX_CAM_X
				call camera_axis
				pop  bc
				djnz camera_loop
				ret

				// Camera (hl), from 0 to D, so that A is seen from B to C - 1
			.camera_axis
				sub  (hl)
				jr   c, camera_back
				cp   b
				jr   c, camera_back
				cp   c
				ret  c
				ld   a, (hl)
				cp   d
				ret  nc
				inc  (hl)
				ret
			.camera_back
				ld   a, (hl)
				or   a
				ret  z
				dec  (hl)
		#endasm
	}

	// Camera on the player, at once
	void reset_camera (void) {
		#asm
				ld   b, 64
				jr   camera_loop
		#endasm
	}
#endif

void init_player (void) {
	#asm
			ld   a, 0 + SCR_INICIO
			ld   (_n_pant), a
			ld   b, 255                     // y_pant, x_pant = n_pant / MAP_W, n_pant % MAP_W
		.init_room
			inc  b
			sub  0 + MAP_W
			jr   nc, init_room
			add  a, 0 + MAP_W
			ld   (_x_pant), a
			ld   a, b
			ld   (_y_pant), a

			ld   hl, _player
			ld   de, _player + 1
			ld   bc, 17
			ld   (hl), b
			ldir
			ld   a, PLAYER_INI_X * 4
			ld   (_gpx), a
			call Ashl16_HL
			ld   (PL_X), hl
			ld   a, PLAYER_INI_Y * 4
			ld   (_gpy), a
			call Ashl16_HL
			ld   (PL_Y), hl
			ld   a, 1
			ld   (PL_POSSEE), a
			ld   a, PLAYER_LIFE
			ld   (PL_LIFE), a
	#endasm
}

#ifdef ENABLE_FANTIES
	// Fanty enit starts at en_x, en_y, still
	void fanty_init (void) {
		#asm
				call fanty_addr
				ld   a, (_en_x)
				call fanty_put
				ld   a, (_en_y)
			.fanty_put
				push hl
				call Ashl16_HL
				ex   de, hl
				pop  hl
				ld   (hl), e
				inc  hl
				ld   (hl), d
				inc  hl
				xor  a
				ld   (hl), a
				inc  hl
				ld   (hl), a
				inc  hl
				ret

				// HL = fanties [enit]
			.fanty_addr
				ld   a, (_enit)
				add  a, a
				add  a, a
				add  a, a
				ld   e, a
				ld   d, 0
				ld   hl, _fanties
				add  hl, de
		#endasm
	}
#endif

#ifdef ENABLE_ANIMATED_TILES
	#asm
			// Carry if tile A is animated. Keeps everything
		.tile_animated
			cp   ENABLE_ANIMATED_TILES
			ccf
			ret  nc
			cp   TILE_BOX
			ret  c
			cp   TILE_HOTSPOTS + 3
			ccf
			ret
	#endasm
#endif

#ifdef ENABLE_PICKUPS
	#asm
			// HL = room_pickups [n_pant]. Keeps BC, DE
		.pickups_addr
			push de
			ld   hl, (_n_pant)
			ld   h, 0
			add  hl, hl
			ld   de, _room_pickups
			add  hl, de
			pop  de
			ret
	#endasm
#endif

void draw_scr (void) {
	#asm
			call _zx81_forget
			xor  a
			ld   (_enems), a
			ld   (_enems + 8), a
			ld   (_enems + 16), a
			ld   (_hs_t), a
			call _zx81_unpack_room

			call room_flag
			ld   a, (hl)
			ld   (_rda), a
		#ifndef DEACTIVATE_KEYS
				and  ROOM_LOCK
				call nz, _zx81_no_lock
				ld   a, (_rda)
		#endif

			and  ROOM_HOTSPOT
			ld   hl, _hs_t
			jr   z, room_hs
			ld   (hl), 0
		.room_hs
			ld   a, (hl)
			or   a
			jr   z, room_hs_done
			cp   3
			jr   nz, room_hs_tile
			xor  a                          // Refills are the first
		.room_hs_tile
			add  a, TILE_HOTSPOTS
			ld   c, a
			ld   hl, _hs_y
			ld   a, (hl)
		#if ROOM_W == 8
				add  a, a
				add  a, a
				ld   (hl), a                // In cells
				add  a, a
		#else
				sla  (hl)
				sla  (hl)                   // In cells
				call mul_w
		#endif
			ld   hl, _hs_x
			add  a, (hl)
			sla  (hl)
			sla  (hl)
			ld   e, a
			ld   d, 0
			ld   hl, _map_buff
			add  hl, de
			ld   a, (hl)
			ld   (_hs_under), a
			ld   (hl), c
		.room_hs_done

		#if defined (ENABLE_PICKUPS) || defined (ENABLE_ANIMATED_TILES)
				xor  a
			#ifdef ENABLE_PICKUPS
					ld   (_pk_n), a
					ld   (_pk_left), a
					ld   hl, 1
					ld   (_gp_gen), hl
			#endif
			#ifdef ENABLE_ANIMATED_TILES
					ld   (_ta_n), a
			#endif
				ld   hl, _map_buff
			.room_tiles
				ld   (_gpit), a
				ld   a, (hl)
				or   a
				jr   z, room_tiles_next
				ld   c, a

			#ifdef ENABLE_PICKUPS
					push hl
					ld   b, 0
					ld   hl, _comportamiento_tiles
					add  hl, bc
					bit  6, (hl)
					pop  hl
					jr   z, room_pickup_done
					ld   a, (_pk_n)
					cp   PICKUPS_MAX
					jr   nc, room_pickup_done
					push hl
					call pickups_addr           // Got already?
					ld   de, (_gp_gen)
					ld   a, (hl)
					and  e
					ld   e, a
					inc  hl
					ld   a, (hl)
					and  d
					or   e
					pop  hl
					ld   a, 255
					jr   z, room_pickup_there
					ld   (hl), 0
					jr   room_pickup_put
				.room_pickup_there
					ld   de, _pk_left
					ld   a, (de)
					inc  a
					ld   (de), a
					ld   a, (_gpit)
				.room_pickup_put
					push hl
					ld   hl, _pk_n
					ld   e, (hl)
					inc  (hl)
					ld   d, 0
					ld   hl, _pk_p
					add  hl, de
					ld   (hl), a
					ld   hl, (_gp_gen)
					add  hl, hl
					ld   (_gp_gen), hl
					pop  hl
				.room_pickup_done
			#endif

			#ifdef ENABLE_ANIMATED_TILES
					ld   a, c
					call tile_animated
					jr   nc, room_tiles_next
					ld   a, (_ta_n)
					cp   0 + TILANIM_PERIOD
					jr   nc, room_tiles_next
					push hl
					ld   e, a
					inc  a
					ld   (_ta_n), a
					ld   d, 0
					ld   hl, _ta_p
					add  hl, de
					ld   a, (_gpit)
					ld   (hl), a
					pop  hl
			#endif

			.room_tiles_next
				inc  hl
				ld   a, (_gpit)
				inc  a
				cp   0 + ROOM_TILES
				jr   nz, room_tiles
		#endif

			// From tiles to cells. en_1 = where it ends, en_1 and en_2 in order
			xor  a
		.room_enems
			ld   (_enit), a
			call _enems_get

		#ifndef RESPAWN_ON_ENTER
				ld   hl, _rda               // Killed?
				srl  (hl)
				jr   nc, room_enem_alive
			#ifdef RANDOM_RESPAWN
					ld   a, (_en_t)
					or   a
					jr   z, room_enem_alive
					cp   EN_PLATFORM
					jr   z, room_enem_alive
					ld   a, EN_DEAD
			#else
					xor  a
			#endif
				ld   (_en_t), a
			.room_enem_alive
		#endif

			ld   hl, _en_x
			sla  (hl)
			sla  (hl)
			inc  hl
			sla  (hl)
			sla  (hl)

		#ifdef ENABLE_FANTIES
				call _fanty_init
		#endif

		#ifdef PLAYER_CAN_FIRE
			#if ENEMS_LIFE_GAUGE > 1
					ld   hl, (_enit)
					ld   h, 0
					ld   de, _en_life
					add  hl, de
					ld   (hl), ENEMS_LIFE_GAUGE
			#endif
		#endif

		#ifdef ENABLE_DIAGONAL_ENEMS
				ld   hl, _en_v
				bit  1, (hl)
				jr   z, room_enem_one_axis
				ld   a, (_en_2)             // The vertical one goes to en_diag
				add  a, a
				add  a, a
				ld   c, a
				ld   a, (_en_y)
				ld   b, a
				ld   d, 1
				ld   a, c
				cp   b
				jr   nc, room_enem_diag
				ld   d, 255
				ld   c, b
				ld   b, a
			.room_enem_diag
				push de
				call diag_addr
				pop  de
				ld   (hl), b
				inc  hl
				ld   (hl), c
				inc  hl
				ld   (hl), d
			.room_enem_one_axis
		#endif

			ld   a, (_en_1)
			add  a, a
			add  a, a
			ld   c, a                       // en_2
			ld   hl, _en_x
			ld   a, (_en_v)
		#ifdef ENABLE_DIAGONAL_ENEMS
				dec  a
				jr   nz, room_enem_axis
		#else
				or   a
				jr   z, room_enem_axis
		#endif
			inc  hl
		.room_enem_axis
			ld   b, (hl)                    // en_1
			ld   d, 1                       // en_m
			ld   a, c
			cp   b
			jr   nc, room_enem_sorted
			ld   d, 255
			ld   c, b
			ld   b, a
		.room_enem_sorted
			ld   hl, _en_1
			ld   (hl), b
			inc  hl
			ld   (hl), c
			inc  hl
			ld   (hl), d
			call _enems_put
			ld   a, (_enit)
			inc  a
			cp   MAX_ENEMS
		#ifdef ENABLE_DIAGONAL_ENEMS
				jp   nz, room_enems
		#else
				jr   nz, room_enems
		#endif

			ld   a, SPR_HIDDEN
			ld   (_sprites + SPR_SIZE + 2), a
			ld   (_sprites + SPR_SIZE * 2 + 2), a
			ld   (_sprites + SPR_SIZE * 3 + 2), a
			xor  a
			ld   (_en_ct), a

			call _zx81_draw_room
			call _reset_camera
			ld   a, (_n_pant)
			ld   (_on_pant), a
		#ifdef ENABLE_CUSTOM_CODE
				call _entering_screen
		#endif
		#ifdef MSC_ENTERING
				call _script_entering
		#endif
	#endasm
}

void player_hit (void) {
	#asm
			ld   a, (PL_ESTADO)
			cp   EST_PARP
			ret  z
			ld   hl, PL_LIFE
			ld   a, (hl)
			or   a
			jr   z, hit_no_life
			dec  (hl)
		.hit_no_life
			ld   a, EST_PARP
			ld   (PL_ESTADO), a
			ld   a, PLAYER_FLICKERS
			ld   (PL_CT_ESTADO), a
		#ifdef PLAYER_MOGGY_STYLE
				ld   hl, (PL_VX)
				call neg_hl
				ld   (PL_VX), hl
				ld   hl, (PL_VY)
				call neg_hl
				ld   (PL_VY), hl
		#else
				ld   hl, -PLAYER_MAX_VY_SALTANDO
				ld   (PL_VY), hl
				xor  a
				ld   (PL_SALTANDO), a
		#endif
			ld   a, 1
			ld   (_hud_dirty), a
		#ifdef ENABLE_CUSTOM_CODE
				jp   _player_was_hit
		#else
				ret
		#endif

		#ifdef PLAYER_MOGGY_STYLE
			.neg_hl
				xor  a
				sub  l
				ld   l, a
				sbc  a, a
				sub  h
				ld   h, a
		#endif
	#endasm
}

#ifndef DEACTIVATE_KEYS
	// Open tile cx1, cy1 if it is a lock and there are keys
	void open_lock (void) {
		#asm
				ld   a, (PL_KEYS)
				or   a
				ret  z
				call get_tile
				cp   TILE_LOCK
				ret  nz
				ld   hl, PL_KEYS
				dec  (hl)
				call room_flag
				ld   a, (hl)
				or   ROOM_LOCK
				ld   (hl), a
				ld   a, 1
				ld   (_hud_dirty), a
				jp   clear_tile
		#endasm
	}
#endif

#ifdef PLAYER_PUSH_BOXES
	// If there is a box in tile cx1, cy1, move it to rdx, rdy, if there is nothing
	void push_box (void) {
		#asm
				call get_tile
				cp   TILE_BOX
				ret  nz
				ld   a, (_rdy)
				cp   ROOM_H
				ret  nc
				add  a, a
				add  a, a
				ld   d, a                       // DE = its cells
				ld   a, (_rdx)
				cp   ROOM_W
				ret  nc
				add  a, a
				add  a, a
				ld   e, a

				// Not over an enemy
				ld   hl, _enems
				ld   b, MAX_ENEMS
			.push_enems
				ld   a, (hl)
				dec  a                          // 0 is none
				cp   EN_BOOM - 1
				push hl
				jr   nc, push_enems_next
				inc  hl
				inc  hl
				inc  hl
				ld   a, (hl)
				add  a, 3
				sub  e
				cp   7
				jr   nc, push_enems_next
				inc  hl
				ld   a, (hl)
				add  a, 3
				sub  d
				cp   7
				jr   nc, push_enems_next
				pop  hl
				ret
			.push_enems_next
				pop  hl
				ld   a, b                       // += 8
				ld   bc, 8
				add  hl, bc
				ld   b, a
				djnz push_enems

				srl  e
				srl  e
				ld   a, d
			#if ROOM_W == 8
					add  a, a
			#else
					srl  a
					srl  a
					call mul_w
			#endif
				add  a, e
				ld   e, a
				ld   d, 0
				ld   hl, _map_attr
				add  hl, de
				ld   a, (hl)
				or   a
				ret  nz
				ld   hl, _map_buff
				add  hl, de
				ld   a, (hl)
				cp   TILE_HOTSPOTS
				ret  nc

			#ifdef MSC_TILE_PUSHED
					ld   (_moved_tile), a
					ld   a, (_rdx)
					ld   (_moved_x), a
					ld   a, (_rdy)
					ld   (_moved_y), a
					ld   a, 1
					ld   (_sc_pushed), a
			#endif

				call clear_tile
				ld   a, (_rdx)
				ld   e, a
				ld   a, (_rdy)
				ld   d, a
				ld   a, TILE_BOX
				jp   put_tile
		#endasm
	}
#endif

#ifdef PLAYER_CAN_FIRE
	void fire_bullet (void) {
		#asm
				ld   hl, _bullets
				ld   b, 0 + MAX_BULLETS
				ld   de, 8
			.fire_search
				ld   a, (hl)
				or   a
				jr   z, fire_found
				add  hl, de
				djnz fire_search
				ret

				// C, B = where. E, D = how it moves
			.fire_found
				ld   d, a
				ld   e, a
				ld   a, (_gpx)
				ld   c, a
				ld   a, (_gpy)
				ld   b, a
				ld   a, (PL_FACING)
			#ifdef PLAYER_MOGGY_STYLE
					cp   4
					jr   c, fire_sideways
					inc  c
					cp   4
					jr   nz, fire_down
					dec  b
					ld   d, -PLAYER_BULLET_SPEED
					jr   fire_set
				.fire_down
					ld   a, b
					add  a, 4
					ld   b, a
					ld   d, PLAYER_BULLET_SPEED
					jr   fire_set
				.fire_sideways
			#endif
				or   a
				ld   a, b
				ld   b, PLAYER_BULLET_Y_OFFSET
				jr   nz, fire_left
				inc  c
				inc  c
				inc  c
				inc  c
				ld   e, PLAYER_BULLET_SPEED
				jr   fire_offset
			.fire_left
				dec  c
				ld   e, -PLAYER_BULLET_SPEED
			.fire_offset
				add  a, b
				ld   b, a

			.fire_set
				ld   (hl), 1
				push hl
				inc  hl
				ld   (hl), c
				inc  hl
				ld   (hl), b
				inc  hl
				ld   (hl), e
				inc  hl
				ld   (hl), d
				pop  hl

				// Bullet HL at C, B is lost if it is out of the room or in an obstacle
			.bullet_check
				ld   a, c
				cp   ROOM_W * 4
				jr   nc, bullet_lost
				ld   a, b
				cp   0 + ROOM_ROWS
				jr   nc, bullet_lost
				srl  a
				srl  a
				srl  c
				srl  c
				push hl
				call attr_2
				ld   a, l
				pop  hl
				and  8
				ret  z
			.bullet_lost
				ld   (hl), 0
		#endasm
	}

	void bullets_move (void) {
		#asm
				ld   hl, _bullets
				ld   b, 0 + MAX_BULLETS
			.bullets_loop
				push bc
				ld   a, (hl)
				or   a
				jr   z, bullets_next
				push hl
				inc  hl
				ld   d, h
				ld   e, l                       // -> x, y
				ld   c, (hl)
				inc  hl
				ld   b, (hl)
				inc  hl
				ld   a, (hl)
				add  a, c
				ld   c, a
				inc  hl
				ld   a, (hl)
				add  a, b
				ld   b, a
				ex   de, hl
				ld   (hl), c
				inc  hl
				ld   (hl), b
				pop  hl
				call bullet_check
			.bullets_next
				ld   de, 8
				add  hl, de
				pop  bc
				djnz bullets_loop
		#endasm
	}
#endif

#ifdef ENABLE_ANIMATED_TILES
	// One tile per step at most, and only if there is nothing else to draw
	void tilanims_do (void) {
		#asm
			#if ROOM_W == 8
					ld   a, (_upd_n)
					or   a
					ret  nz
			#endif
				ld   a, (_maincounter)
				and  0 + TILANIM_PERIOD - 1
				ld   hl, _ta_n
				cp   (hl)
				ret  nc
				ld   e, a
				ld   d, 0
				ld   hl, _ta_p
				add  hl, de
				ld   c, (hl)
				ld   e, c
				ld   hl, _map_buff
				add  hl, de
				ld   a, (hl)
				call tile_animated              // It may have become something else
				ret  nc
				xor  1
				ld   b, a
				ld   a, c
			#if ROOM_W == 8
					and  7
					ld   e, a
					ld   a, c
					rrca
					rrca
					rrca
					and  31
					ld   d, a
			#else
					ld   d, 255
				.tilanims_row
					inc  d
					sub  ROOM_W
					jr   nc, tilanims_row
					add  a, ROOM_W
					ld   e, a
			#endif
				ld   a, b
				jp   put_tile
		#endasm
	}
#endif

#ifdef ENABLE_PICKUPS
	// The centre of the player is in tile cx1, cy1, which is a pick-up
	void get_pickup (void) {
		#asm
				call get_tile
				ld   c, e
				ld   a, (_pk_n)
				or   a
				jr   z, pickup_done
				ld   b, a
				ld   de, 1                      // Its bit
				ld   hl, _pk_p
			.pickup_loop
				ld   a, (hl)
				cp   c
				jr   nz, pickup_next
				ld   (hl), 255
				push hl
				call pickups_addr
				ld   a, (hl)
				or   e
				ld   (hl), a
				inc  hl
				ld   a, (hl)
				or   d
				ld   (hl), a
				ld   hl, _pk_left
				dec  (hl)
				pop  hl
			.pickup_next
				inc  hl
				sla  e
				rl   d
				djnz pickup_loop
			.pickup_done
				ld   hl, PL_PICKUPS
				inc  (hl)
				ld   a, 1
				ld   (_hud_dirty), a
				jp   clear_tile
		#endasm
	}
#endif

#asm
		// These come from MK1, for both axes

		// A = attr (cx1, cy1) | attr (cx2, cy2). Keeps DE
	.row_attr                               // With cy1 = cy2 = A
		ld   (_cy1), a
		ld   (_cy2), a
	.cm_two_points
		ld   a, (_cx1)
		ld   c, a
		ld   a, (_cy1)
		call attr_2
		push hl
		ld   a, (_cx2)
		ld   c, a
		ld   a, (_cy2)
		call attr_2
		ld   a, l
		pop  hl
		or   l
		ret

		// cx1, cx2 = columns of the player
	.player_cols
		ld   a, (_gpx)
		inc  a
		ld   b, a
		srl  a
		srl  a
		ld   (_cx1), a
		ld   a, b
		inc  a
		srl  a
		srl  a
		ld   (_cx2), a
		ret

		// HL = HL or DE, what is nearer 0. DE has the sign of the limit
	.limit_neg
		bit  7, h
		ret  z
		or   a
		sbc  hl, de
		add  hl, de
		ret  nc
		ex   de, hl
		ret
	.limit_pos
		bit  7, h
		ret  nz
		or   a
		sbc  hl, de
		add  hl, de
		ret  c
		ex   de, hl
		ret

		// HL = speed, with key E of pad0 to go back, D to go on, or friction if there
		// is none. Returns A = 1 back, 2 on, 0 none
	.axis_speed
		ld   a, (_pad0)
		ld   b, a
		and  e
		jr   z, axis_back
		ld   a, b
		and  d
		jr   z, axis_on
		ld   a, h
		or   l
		ret  z
		bit  7, h
		jr   nz, axis_friction
		ld   de, -PLAYER_RX
		add  hl, de
		bit  7, h
		jr   nz, axis_still
		xor  a
		ret
	.axis_friction
		ld   de, PLAYER_RX
		add  hl, de
		xor  a
		bit  7, h
		ret  nz
	.axis_still
		ld   hl, 0
		xor  a
		ret
	.axis_back
		ld   de, -PLAYER_AX
		add  hl, de
		ld   de, -PLAYER_MAX_VX
		call limit_neg
		ld   a, 1
		ret
	.axis_on
		ld   de, PLAYER_AX
		add  hl, de
		ld   de, PLAYER_MAX_VX
		call limit_pos
		ld   a, 2
		ret

		// HL = position HL + speed DE, from 0 to BC. A = in cells. Keeps DE
	.axis_move
		add  hl, de
		bit  7, h
		jr   z, axis_not_0
		ld   hl, 0
	.axis_not_0
		or   a
		sbc  hl, bc
		add  hl, bc
		jr   c, axis_cells
		ld   h, b
		ld   l, c
	.axis_cells
		ld   b, h
		ld   a, l
		rla
		rl   b
		rla
		rl   b
		ld   a, b
		ret

		// The side which goes first, with position A and speed D: A = its tile,
		// E = the next one, D = where to stop, from its first cell
	.axis_side
		inc  a
		bit  7, d
		ld   de, 0x03FF
		jr   nz, axis_side_tile
		inc  a
		ld   de, 0xFD01
	.axis_side_tile
		srl  a
		srl  a
		ld   b, a
		add  a, e
		ld   e, a
		ld   a, b
		ret
#endasm

#ifdef PLAYER_MOGGY_STYLE
	// Vertical axis in top view, as the horizontal one. The box is 2x2 cells,
	// in the middle of the player
	void move_vertical (void) {
		#asm
				ld   hl, (PL_VY)
				ld   de, sp_DOWN * 256 + sp_UP
				call axis_speed
				ld   (PL_VY), hl
			#ifndef FAKE_SIDE_VIEW
					or   a
					jr   z, vert_facing
					add  a, a                   // 4 up, 6 down
					add  a, 2
					ld   (PL_FACING), a
				.vert_facing
			#endif

				ex   de, hl
				ld   hl, (PL_Y)
				ld   bc, 0 + MAX_GPY * 64
				call axis_move
				ld   (PL_Y), hl
				ld   (_gpy), a

				ld   a, d
				or   e
				ret  z
				call player_cols
				ld   a, (_gpy)
				call axis_side
				ld   b, a
				ld   a, e
				ld   (_rdy), a
				ld   a, b
				call row_attr
				and  8
				ret  z
				ld   a, (_cy1)
				add  a, a
				add  a, a
				add  a, d
				ld   (_gpy), a
				call Ashl16_HL
				ld   (PL_Y), hl
				ld   hl, 0
				ld   (PL_VY), hl

			#ifndef DEACTIVATE_KEYS
					call _open_lock
					ld   hl, _cx1
					ld   a, (_cx2)
					cp   (hl)
					ld   (hl), a
					call nz, _open_lock
			#endif

			#ifdef PLAYER_PUSH_BOXES
					ld   a, (_gpx)
					add  a, 2
					srl  a
					srl  a
					ld   (_cx1), a
					ld   (_rdx), a
					jp   _push_box
			#endif
		#endasm
	}
#else
	// Vertical axis in side view
	void move_vertical (void) {
		#asm
				ld   a, (_gpy)
				add  a, 4
				ld   (_feet), a
				ld   hl, (PL_VY)

			#ifdef PLAYER_HAS_JETPAC
					ld   a, (_pad0)
					and  0 + BUTTON_JUMP
					cp   0 + BUTTON_JUMP
					jr   z, vert_jetpac
					ld   de, -PLAYER_INCR_JETPAC
					add  hl, de
					ld   de, -PLAYER_MAX_VY_JETPAC - PLAYER_G
					call limit_neg
				.vert_jetpac
			#endif

			#ifdef PLAYER_HAS_JUMP
					ld   a, (_pad0)
					and  0 + BUTTON_JUMP
					cp   0 + BUTTON_JUMP
					jr   z, jump_not_pressed
					ld   a, (PL_SALTANDO)
					or   a
					jr   nz, jump_goes_on
					ld   a, (PL_POSSEE)
					or   a
					jr   z, jump_done
					ld   hl, 1                  // saltando = 1, cont_salto = 0
					ld   (PL_SALTANDO), hl
					ld   hl, -PLAYER_VY_INICIAL_SALTO
					jr   jump_done
				.jump_goes_on
					ld   a, (PL_CONT_SALTO)
					cp   PLAYER_JUMP_STEPS
					jr   nc, jump_done
					inc  a
					ld   (PL_CONT_SALTO), a
					ld   de, -PLAYER_INCR_SALTO
					add  hl, de
					ld   de, -PLAYER_MAX_VY_SALTANDO
					call limit_neg
					jr   jump_done
				.jump_not_pressed
					xor  a
					ld   (PL_SALTANDO), a
				.jump_done
			#endif

				ld   de, PLAYER_G
				add  hl, de
				ld   de, PLAYER_MAX_VY_CAYENDO
				call limit_pos
				ld   (PL_VY), hl

				ex   de, hl
				ld   hl, (PL_Y)
				ld   bc, 0 + MAX_GPY * 64
				call axis_move
				ld   (PL_Y), hl
				ld   (_gpy), a

				call player_cols
				xor  a
				ld   (PL_POSSEE), a
				ld   a, (_gpy)
				bit  7, d
				jr   z, vert_down

				// Going up
				srl  a
				srl  a
				call row_attr
				and  8
				ret  z
				ld   a, PLAYER_JUMP_STEPS
				ld   (PL_CONT_SALTO), a
				ld   a, (_cy1)
				inc  a
				add  a, a
				add  a, a
				ld   (_gpy), a

				// Stop at A
			.vert_stop
				call Ashl16_HL
				ld   (PL_Y), hl
				ld   hl, 0
				ld   (PL_VY), hl
				ret

			.vert_down
				and  3
				jr   z, vert_aligned
				ld   a, (_gpy)                  // Partly into the next row of tiles
				add  a, 3
				srl  a
				srl  a
				call row_attr
				bit  3, a
				jr   nz, vert_lands
				and  4
				ret  z
				ld   a, (_feet)
				dec  a
				srl  a
				srl  a
				ld   hl, _cy1
				cp   (hl)
				ret  nc
			.vert_lands
				ld   a, (_gpy)
				and  0xFC
				ld   (_gpy), a

				// Aligned: what's under?
			.vert_aligned
				ld   a, (_gpy)
				srl  a
				srl  a
				inc  a
				call row_attr
				and  12
				ld   c, a
				jr   nz, vert_on
				ld   a, (_cy1)
				cp   ROOM_H
				ret  nz
				ld   a, (_y_pant)
				cp   0 + MAP_H - 1
				ret  nz
			.vert_on
			#ifdef JUMP_DOWN_PLATFORM
					// One cell into the platform, it does not stop the player any more
					ld   a, c
					cp   4
					jr   nz, vert_stays
					ld   a, (_pad0)
					and  sp_DOWN
					jr   nz, vert_stays
					ld   hl, _gpy
					inc  (hl)
					ld   a, (hl)
					jr   vert_stop
				.vert_stays
			#endif
				ld   a, 1
				ld   (PL_POSSEE), a
				ld   a, (_gpy)
				jr   vert_stop
		#endasm
	}
#endif

// The player is 4x4 cells. It collides with a box two cells wide, in the middle:
// columns gpx + 1 and gpx + 2. In side view, rows gpy to gpy + 3.
void move (void) {
	#asm
			call _move_vertical

			// Horizontal

			ld   hl, (PL_VX)
			ld   de, sp_RIGHT * 256 + sp_LEFT
			call axis_speed
			ld   (PL_VX), hl
			or   a
			jr   z, horz_facing
			dec  a
			ld   a, 0                       // Right
			jr   nz, horz_face
		#ifdef PLAYER_MOGGY_STYLE
				ld   a, 2
		#else
				ld   a, 4
		#endif
		.horz_face
			ld   (PL_FACING), a
		.horz_facing

			ex   de, hl
			ld   hl, (PL_X)
			ld   bc, 0 + MAX_GPX * 64
			call axis_move
			ld   (PL_X), hl
			ld   (_gpx), a

			ld   c, a
			ld   a, d
			or   e
			jr   z, horz_done
			ld   a, c
			call axis_side
			ld   (_cx1), a
			ld   (_cx2), a
			ld   a, e
			ld   (_rdx), a
			ld   a, (_gpy)
			ld   c, a
			add  a, BOX_TOP
			srl  a
			srl  a
			ld   (_cy1), a
			ld   a, c
			add  a, BOX_BOTTOM
			srl  a
			srl  a
			ld   (_cy2), a
			call cm_two_points
			and  8
			jr   z, horz_done
			ld   a, (_cx1)
			add  a, a
			add  a, a
			add  a, d
			ld   (_gpx), a
			call Ashl16_HL
			ld   (PL_X), hl
			ld   hl, 0
			ld   (PL_VX), hl

		#ifndef DEACTIVATE_KEYS
				call _open_lock
				ld   hl, _cy1
				ld   a, (_cy2)
				cp   (hl)
				ld   (hl), a
				call nz, _open_lock
		#endif

		#ifdef PLAYER_PUSH_BOXES
				ld   a, (_gpy)
				add  a, 2
				srl  a
				srl  a
				ld   (_cy1), a
				ld   (_rdy), a
				call _push_box
		#endif
		.horz_done

			// The tile in the centre

			ld   a, (_gpx)
			add  a, 2
			srl  a
			srl  a
			ld   (_cx1), a
			ld   c, a
			ld   a, (_gpy)
			add  a, 2
			srl  a
			srl  a
			ld   (_cy1), a
		#if defined (ENABLE_PICKUPS) || !defined (DEACTIVATE_EVIL_TILE)
				call attr_2
				ld   a, l
		#endif

		#ifndef DEACTIVATE_EVIL_TILE
				push af
				rra
				call c, _player_hit
				pop  af
		#endif

		#ifdef ENABLE_PICKUPS
				and  64
				call nz, _get_pickup
		#endif

		#ifdef PLAYER_CAN_FIRE
				ld   a, (_pad_this_frame)
				and  0 + BUTTON_FIRE
				call z, _fire_bullet
		#endif
	#endasm
}

// Cell of the spriteset
// Side view: 0-3 facing right, 4-7 facing left. 0, 1, 2 walk, 3 air.
// Top view: 0-1 right, 2-3 left, 4-5 up, 6-7 down
void player_frame (void) {
	#asm
		#ifdef PLAYER_CUSTOM_FRAME
				call _player_custom_frame
				ld   c, l
		#else
				ld   c, 0
			#ifdef PLAYER_MOGGY_STYLE
					ld   hl, (PL_VX)
					ld   a, h
					or   l
					ld   hl, (PL_VY)
					or   h
					or   l
					jr   z, frame_set
					ld   a, (_gpx)
					ld   hl, _gpy
					add  a, (hl)
					rrca
					and  1
					ld   c, a
			#else
					ld   a, (PL_POSSEE)
					or   a
					ld   a, 3
					jr   z, frame_is
					ld   hl, (PL_VX)
					ld   a, h
					or   l
					jr   z, frame_set
					ld   a, (_gpx)
					rrca
					and  3
					cp   3
					jr   nz, frame_is
					ld   a, 1
				.frame_is
					ld   c, a
			#endif
			.frame_set
				ld   a, (PL_FACING)
				add  a, c
				ld   c, a
		#endif

			ld   a, (PL_ESTADO)
			cp   EST_PARP
			jr   nz, frame_done
			ld   a, (_maincounter)
			rra
			jr   nc, frame_shown
			ld   c, SPR_HIDDEN
		.frame_shown
			ld   hl, PL_CT_ESTADO
			dec  (hl)
			jr   nz, frame_done
			xor  a                          // EST_NORMAL
			ld   (PL_ESTADO), a
		.frame_done

			ld   hl, _sprites               // SPR_PLAYER
			ld   a, (_gpx)
			ld   (hl), a
			inc  hl
			ld   a, (_gpy)
			ld   (hl), a
			inc  hl
			ld   (hl), c
	#endasm
}

// Leave the room when the player pushes against its limits
void flick_screen (void) {
	#asm
		#if defined (PLAYER_WRAP_X) || MAP_W > 1
				ld   hl, (PL_X)
				ld   de, (PL_VX)
				ld   bc, 0 + MAX_GPX * 64
				call at_limit
				jr   z, flick_vert
				jr   nc, flick_to_right

			#ifndef PLAYER_WRAP_X
					ld   a, (_x_pant)
					or   a
					jr   z, flick_vert
				#ifdef ENABLE_CUSTOM_FLICK
						call _flick_left
						ld   a, l
						or   a
						jr   z, flick_vert
				#endif
					ld   hl, _x_pant
					dec  (hl)
					ld   hl, _n_pant
					dec  (hl)
			#endif
				ld   a, MAX_GPX
				jr   flick_x

			.flick_to_right
			#ifndef PLAYER_WRAP_X
					ld   a, (_x_pant)
					cp   0 + MAP_W - 1
					jr   nc, flick_vert
				#ifdef ENABLE_CUSTOM_FLICK
						call _flick_right
						ld   a, l
						or   a
						jr   z, flick_vert
				#endif
					ld   hl, _x_pant
					inc  (hl)
					ld   hl, _n_pant
					inc  (hl)
			#endif
				xor  a
			.flick_x
				ld   (_gpx), a
				call Ashl16_HL
				ld   (PL_X), hl
			.flick_vert
		#endif

			ld   hl, (PL_Y)
			ld   de, (PL_VY)
			ld   bc, 0 + MAX_GPY * 64
			call at_limit
			ret  z
		#if MAP_H > 1
				jr   nc, flick_to_bottom
		#else
				ret  nc
		#endif

			ld   hl, 0
			ld   a, (_y_pant)
			or   a
			jr   z, flick_vy
		#ifdef ENABLE_CUSTOM_FLICK
				call _flick_up
				ld   a, l
				or   a
				ld   hl, 0
				jr   z, flick_vy
		#endif
			ld   hl, _y_pant
			dec  (hl)
			ld   a, (_n_pant)
			sub  0 + MAP_W
			ld   (_n_pant), a
			ld   a, 0 + MAX_GPY
			ld   (_gpy), a
			ld   hl, 0 + MAX_GPY * 64
			ld   (PL_Y), hl
		#ifdef PLAYER_MOGGY_STYLE
				ret
		#else
				ld   hl, -PLAYER_MAX_VY_SALTANDO
		#endif
		.flick_vy
			ld   (PL_VY), hl
			ret

		#if MAP_H > 1
			.flick_to_bottom
				ld   a, (_y_pant)
				cp   0 + MAP_H - 1
				ret  nc
			#ifdef ENABLE_CUSTOM_FLICK
					call _flick_down
					ld   a, l
					or   a
					ret  z
			#endif
				ld   hl, _y_pant
				inc  (hl)
				ld   a, (_n_pant)
				add  a, 0 + MAP_W
				ld   (_n_pant), a
				xor  a
				ld   (_gpy), a
				ld   h, a
				ld   l, a
				ld   (PL_Y), hl
				ret
		#endif

			// Position HL, speed DE, highest position BC. Z = not leaving. If it is,
			// carry = by 0, no carry = by BC
		.at_limit
			ld   a, h
			or   l
			jr   nz, at_limit_top
			bit  7, d
			ret  z
			scf
			ret
		.at_limit_top
			sbc  hl, bc
			jr   nz, at_limit_no
			ld   a, d
			or   e
			ret  z
			bit  7, d
			jr   nz, at_limit_no
			or   a
			ret
		.at_limit_no
			xor  a
	#endasm
}

#ifndef PLAYER_MOGGY_STYLE
	// Carry the player sideways, unless there's a wall
	void platform_carries (void) {
		#asm
				ld   a, (_en_m)
				dec  a
				ld   a, (_gpx)
				jr   nz, carry_left
				add  a, 3
			.carry_left
				srl  a
				srl  a
				ld   (_cx1), a
				ld   (_cx2), a
				ld   a, (_gpy)
				ld   b, a
				srl  a
				srl  a
				ld   (_cy1), a
				ld   a, b
				add  a, 3
				srl  a
				srl  a
				ld   (_cy2), a
				call cm_two_points
				and  8
				ret  nz
				ld   a, (_gpx)
				ld   hl, _en_m
				add  a, (hl)
				cp   MAX_GPX + 1
				jr   c, carry_set
				ld   a, (_gpx)
			.carry_set
				ld   (_gpx), a
				call Ashl16_HL
				ld   (PL_X), hl
		#endasm
	}
#endif

void enem_dies (void) {
	#asm
		#ifdef MSC_KILLED
				ld   hl, _sc_killed
				inc  (hl)
		#endif
		#ifdef MSC_KILLS_ENEMY
				ld   hl, SC_KILLS_ENEMY
				call _script
		#endif
		#ifndef RESPAWN_ON_ENTER
				ld   a, (_enit)
				ld   b, a
				inc  b
				ld   a, 0x80
			.dies_bit
				rlca
				djnz dies_bit
				ld   b, a
				call room_flag
				ld   a, (hl)
				or   b
				ld   (hl), a
		#endif
			ld   a, EN_BOOM
			ld   (_en_t), a
			ld   a, 4                       // Steps to show it
			ld   (_en_m), a
	#endasm
}

#ifndef PLAYER_MOGGY_STYLE
	// The player is over platform en_*, or under it: does it hold them?
	void platform_do (void) {
		#asm
				// Not under its top before, and under it now (or was on it, and it has gone down)
				ld   a, (PL_VY + 1)
				rla
				ret  c
				ld   hl, _feet
				ld   a, (_en_old_y)
				cp   (hl)
				ret  c
				ld   hl, _en_y
				ld   a, (_gpy)
				add  a, 4
				cp   (hl)
				jr   nc, platform_holds
				inc  a
				cp   (hl)
				ret  nz
				ld   a, (PL_POSSEE)
				or   a
				ret  nz
			.platform_holds
				ld   a, (hl)
				sub  4
				ld   (_gpy), a
				call vert_stop
				ld   a, 1
				ld   (PL_POSSEE), a
				ld   a, (_en_v)
			#ifdef ENABLE_DIAGONAL_ENEMS
					dec  a
					ret  z
			#else
					or   a
					ret  nz
			#endif
				ld   a, (_en_moved)
				or   a
				ret  z
				jp   _platform_carries
		#endasm
	}
#endif

// The player touches enemy en_*
void enem_touched (void) {
	#asm
		#ifdef MSC_ENEMY_TOUCHED
				// Once per collision, not in every step of it
				ld   hl, (_enit)
				ld   h, 0
				ld   de, _sc_touch
				add  hl, de
				ld   a, (_maincounter)
				ld   b, a
				sub  (hl)
				ld   (hl), b
				dec  a
				ld   hl, SC_ENEMY_TOUCHED
				call nz, _script
		#endif

		#if defined (PLAYER_KILLS_ENEMIES) && !defined (PLAYER_MOGGY_STYLE)
				ld   hl, (PL_VY)
				ld   a, h
				or   l
				jp   z, _player_hit
				bit  7, h
				jp   nz, _player_hit
				ld   a, (_gpy)
				ld   hl, _en_y
				cp   (hl)
				jp   nc, _player_hit
			#ifdef PLAYER_MIN_KILLABLE
					ld   a, (_en_t)
					cp   PLAYER_MIN_KILLABLE
					jp   c, _player_hit
			#endif
				call _enem_dies
				ld   hl, -PLAYER_MAX_VY_SALTANDO
				ld   (PL_VY), hl
				ld   hl, PLAYER_JUMP_STEPS * 256 + 1
				ld   (PL_SALTANDO), hl
		#else
				jp   _player_hit
		#endif
	#endasm
}

#ifdef PLAYER_CAN_FIRE
	// A bullet hits enemy en_*
	void enem_shot (void) {
		#asm
			#if ENEMS_LIFE_GAUGE > 1
					ld   hl, (_enit)
					ld   h, 0
					ld   de, _en_life
					add  hl, de
					dec  (hl)
					ret  nz
					ld   (hl), ENEMS_LIFE_GAUGE
			#endif
				jp   _enem_dies
		#endasm
	}
#endif

#ifdef RANDOM_RESPAWN
	// Now and then, dead enemy enit comes back as a fanty, from the side which is
	// farther from the player
	void fanty_appears (void) {
		#asm
				call _rand
				ld   a, l
				and  63
				ret  nz
				ld   a, EN_FANTY
				ld   (_en_t), a
				ld   a, (_gpx)
				cp   MAX_GPX / 2
				ld   a, MAX_GPX
				jr   c, fanty_side
				xor  a
			.fanty_side
				ld   (_en_x), a
				call _rand
				ld   a, l
				and  15
				ld   hl, _cam_y
				add  a, (hl)
				ld   (_en_y), a
				jp   _fanty_init
		#endasm
	}
#endif

#ifdef ENABLE_FANTIES
	// Fanty enit flies to the player
	void fanty_do (void) {
		#asm
				call fanty_addr
				ld   de, (_player)              // player.x
				ld   bc, MAX_GPX * 64
				call fanty_axis
				ld   (_en_x), a
				ld   de, (_player + 2)          // player.y
				ld   bc, MAX_GPY * 64
				call fanty_axis
				ld   (_en_y), a
				ret

				// HL -> position and speed, DE = target, BC = highest position
				// Returns A = position in cells, HL += 4
			.fanty_axis
				ld   (fanty_limit), bc
				ld   c, (hl)
				inc  hl
				ld   b, (hl)
				inc  hl
				push hl                         // -> speed
				ld   a, (hl)
				inc  hl
				ld   h, (hl)
				ld   l, a
				ex   de, hl                     // DE = speed, HL = target
				or   a
				sbc  hl, bc
				ex   de, hl                     // HL = speed
				jr   z, fanty_moves             // Already there
				bit  7, d
				ld   de, (_fanty_a)
				jr   z, fanty_faster
				ld   de, (_fanty_na)
			.fanty_faster
				add  hl, de
				bit  7, h                       // Limit it
				jr   nz, fanty_negative
				ld   de, FANTY_MAX_V
				or   a
				sbc  hl, de
				add  hl, de
				jr   c, fanty_moves
				ex   de, hl
				jr   fanty_moves
			.fanty_negative
				ld   de, -FANTY_MAX_V
				or   a
				sbc  hl, de
				add  hl, de
				jr   nc, fanty_moves
				ex   de, hl

			.fanty_moves
				ex   de, hl                     // DE = speed
				ld   h, b
				ld   l, c
				add  hl, de                     // HL = position
				bit  7, h
				jr   nz, fanty_below
				ld   bc, (fanty_limit)
				or   a
				sbc  hl, bc
				add  hl, bc
				jr   c, fanty_write
				ld   h, b
				ld   l, c
				jr   fanty_stop
			.fanty_below
				ld   hl, 0
			.fanty_stop
				ld   de, 0

			.fanty_write
				ld   b, h
				ld   c, l
				pop  hl                         // -> speed
				ld   (hl), e
				inc  hl
				ld   (hl), d
				dec  hl
				dec  hl
				ld   (hl), b
				dec  hl
				ld   (hl), c
				ld   de, 4
				add  hl, de
				ld   a, c                       // BC / 64
				rla
				rl   b
				rla
				rl   b
				ld   a, b
				ret

			.fanty_limit
				defw 0
		#endasm
	}
#endif

#ifdef PLAYER_PUSH_BOXES
	// Enemy en_* has just moved. If it is in an obstacle, back and turn around,
	// or wait there if that is the end of its way
	void enems_obstacle (void) {
		#asm
				ld   a, (_en_x)
				ld   c, a
				ld   a, (_en_y)
				ld   b, a
				ld   a, (_en_m)
				dec  a
				jr   nz, obstacle_tile          // Going back, this is the side
				ld   a, (_en_v)
				or   a
				jr   nz, obstacle_vert
				inc  c
				inc  c
				inc  c
				jr   obstacle_tile
			.obstacle_vert
				inc  b
				inc  b
				inc  b
			.obstacle_tile
			#ifdef ENABLE_DIAGONAL_ENEMS
					push bc
					call obstacle_at
					pop  bc
					jr   nz, obstacle_hit
					ld   a, (_en_v)         // The other corner of that side
					or   a
					jr   z, obstacle_corner
					inc  c
					inc  c
					inc  c
					dec  b
					dec  b
					dec  b
				.obstacle_corner
					inc  b
					inc  b
					inc  b
					call obstacle_at
					ret  z
				.obstacle_hit
			#else
					srl  c
					srl  c
					ld   a, b
					srl  a
					srl  a
					call attr_2
					ld   a, l
					and  8
					ret  z
			#endif
				ld   hl, _en_x
				ld   a, (_en_v)
				or   a
				jr   z, obstacle_back
				inc  hl
			.obstacle_back
				ld   a, (_en_m)
				neg
				ld   b, a
				add  a, (hl)
				ld   (hl), a
				ld   hl, _en_2                  // At the end of its way, it can't go back
				bit  7, b
				jr   z, obstacle_end
				dec  hl                         // en_1
			.obstacle_end
				cp   (hl)
				jr   z, obstacle_waits
				ld   a, b
				ld   (_en_m), a
			.obstacle_waits
				xor  a
				ld   (_en_moved), a
			#ifdef ENABLE_DIAGONAL_ENEMS
					ret

				.obstacle_at
					srl  c
					srl  c
					ld   a, b
					srl  a
					srl  a
					call attr_2
					ld   a, l
					and  8
			#endif
		#endasm
	}
#endif

#ifdef ENABLE_DIAGONAL_ENEMS
	#asm
			// HL = en_diag [enit]. Keeps BC
		.diag_addr
			ld   a, (_enit)
			ld   e, a
			add  a, a
			add  a, e
			ld   e, a
			ld   d, 0
			ld   hl, _en_diag
			add  hl, de
			ret

			// en_1, en_2, en_m <-> those in en_diag
		.diag_swap
			call diag_addr
			ld   de, _en_1
			ld   b, 3
		.diag_swap_loop
			ld   a, (de)
			ld   c, (hl)
			ld   (hl), a
			ld   a, c
			ld   (de), a
			inc  hl
			inc  de
			djnz diag_swap_loop
			ld   (_en_next), a
			ret
	#endasm
#endif

// Move the enemies, and see what they do to the player, who has moved already
void enems_move (void) {
	#asm
		#ifdef ENABLE_FANTIES
				ld   a, (_gpx)                  // Is the player hidden?
				add  a, 2
				srl  a
				srl  a
				ld   c, a
				ld   a, (_gpy)
				add  a, 2
				srl  a
				srl  a
				call attr_2
				bit  1, l
				ld   hl, FANTY_A
				ld   de, -FANTY_A
				jr   z, enems_not_hidden
				ex   de, hl
			.enems_not_hidden
				ld   (_fanty_a), hl
				ld   (_fanty_na), de
		#endif

			ld   hl, _en_ct
			inc  (hl)
			ld   hl, _sprites + SPR_SIZE          // The first is the player
			ld   (_en_spr), hl
			xor  a

		.enems_loop
			ld   (_enit), a
			call _enems_get
			ld   a, (_en_t)
			or   a
			jp   z, enems_next

			cp   EN_BOOM
			jr   nz, enems_alive
			ld   hl, _en_m                  // Steps left to show it
			dec  (hl)
			jp   nz, enems_done
		#ifdef RANDOM_RESPAWN
				ld   a, EN_DEAD
		#else
				xor  a
		#endif
			ld   (_en_t), a
			jp   enems_done

		.enems_alive
		#ifdef RANDOM_RESPAWN
				cp   EN_DEAD
				jr   nz, enems_not_dead
				call _fanty_appears
				jp   enems_done
			.enems_not_dead
		#endif
			ld   a, (_en_y)
			ld   (_en_old_y), a
			xor  a
			ld   (_en_moved), a
			ld   a, (_en_m)
			ld   (_en_next), a

		#ifdef ENABLE_FANTIES
				ld   a, (_en_t)
				cp   EN_FANTY
				jr   nz, enems_not_fanty
				call _fanty_do
				jp   enems_touch
			.enems_not_fanty
		#endif

		#ifdef ENABLE_CUSTOM_ENEMS
				ld   a, (_en_t)
				cp   EN_PLATFORM + 1
				jr   c, enems_lineal
				call _extra_enems_move
				jr   enems_touch
			.enems_lineal
		#endif

			// Not in every step if it is slow. Not if it has nowhere to go
			ld   a, (_en_ct)
			ld   hl, _en_mask
			and  (hl)
			jr   nz, enems_touch

		#ifdef ENABLE_DIAGONAL_ENEMS
				ld   hl, enems_touch        // To come back there
				push hl
				ld   a, (_en_v)
				cp   2
				jr   z, enems_diagonal
			.enems_one_axis
		#endif
			ld   a, (_en_2)
			ld   c, a
			ld   a, (_en_1)
			ld   b, a
			cp   c
			jr   z, enems_moved

			ld   hl, _en_x
			ld   a, (_en_v)
			or   a
			jr   z, enems_axis
			inc  hl                         // en_y
		.enems_axis
			ld   a, (_en_m)
			add  a, (hl)
			ld   (hl), a
			ld   hl, _en_next               // Where to, in the next step
			cp   b
			jr   nz, enems_not_1
			ld   (hl), 1
		.enems_not_1
			cp   c
			jr   nz, enems_not_2
			ld   (hl), 255
		.enems_not_2
			ld   a, 1
			ld   (_en_moved), a

		#ifdef PLAYER_PUSH_BOXES
				call _enems_obstacle
		#endif

		.enems_moved
		#ifdef ENABLE_DIAGONAL_ENEMS
				ret

				// The same, for each axis. The vertical one turns now
			.enems_diagonal
				call diag_swap
				ld   a, 1
				ld   (_en_v), a
				call enems_one_axis
				ld   hl, _en_moved
				ld   a, (hl)
				or   a
				jr   z, enems_diag_same
				ld   (hl), 0
				ld   a, (_en_next)
				ld   (_en_m), a
			.enems_diag_same
				call diag_swap
				xor  a
				ld   (_en_v), a
				call enems_one_axis
				ld   a, 2
				ld   (_en_v), a
				ret
		#endif

		.enems_touch
		#ifdef PLAYER_CAN_FIRE
				ld   a, (_en_t)
				cp   EN_PLATFORM
				jr   z, enems_shot_done
				ld   hl, _bullets
				ld   b, MAX_BULLETS
			.enems_shot
				ld   a, (hl)
				or   a
				jr   z, enems_shot_next
				inc  hl
				ld   a, (_en_x)
				ld   c, a
				ld   a, (hl)                // Over the enemy?
				inc  hl
				sub  c
				cp   4
				jr   nc, enems_shot_no
				ld   a, (_en_y)
				ld   c, a
				ld   a, (hl)
				sub  c
				cp   4
				jr   nc, enems_shot_no
				dec  hl
				dec  hl
				ld   (hl), 0
				call _enem_shot
				ld   a, (_en_t)
				cp   EN_BOOM
				jp   z, enems_done
				jr   enems_shot_done        // One per step
			.enems_shot_no
				dec  hl
				dec  hl
			.enems_shot_next
				ld   de, 8
				add  hl, de
				djnz enems_shot
			.enems_shot_done
		#endif

			// Near the player? Two cells or less
			ld   a, (_en_x)
			ld   c, a
			ld   a, (_gpx)
			add  a, 2
			sub  c
			cp   5
			jr   nc, enems_turn
		#ifndef PLAYER_MOGGY_STYLE
				ld   a, (_en_t)
				cp   EN_PLATFORM
				jr   nz, enems_touch_y
				call _platform_do
				jr   enems_turn
			.enems_touch_y
		#endif
			ld   a, (_en_y)
			ld   c, a
			ld   a, (_gpy)
			add  a, 2
			sub  c
			cp   5
			jr   nc, enems_turn
			call _enem_touched

		.enems_turn
			ld   a, (_en_t)
			cp   EN_BOOM
			jr   z, enems_done
			ld   a, (_en_moved)
			or   a
			jr   z, enems_done
			ld   a, (_en_next)
			ld   (_en_m), a

			// Its sprite
		.enems_done
			ld   a, (_en_t)
			ld   b, SPR_BOOM
			cp   EN_BOOM
			jr   z, enems_frame
			ld   b, SPR_HIDDEN
			jr   nc, enems_frame            // EN_DEAD
			or   a
			jr   z, enems_frame
			add  a, a
			add  a, 6
			ld   b, a
			ld   a, (_en_ct)
			rrca
			rrca
			and  1
			add  a, b
			ld   b, a
		.enems_frame
			ld   hl, (_en_spr)
			ld   a, (_en_x)
			ld   (hl), a
			inc  hl
			ld   a, (_en_y)
			ld   (hl), a
			inc  hl
			ld   (hl), b
			call _enems_put

		.enems_next
			ld   hl, (_en_spr)
			ld   de, SPR_SIZE
			add  hl, de
			ld   (_en_spr), hl
			ld   a, (_enit)
			inc  a
			cp   MAX_ENEMS
			jp   nz, enems_loop
	#endasm
}

// Get the hotspot if the player is over it
void hotspots_do (void) {
	#asm
			ld   a, (_hs_t)
			or   a
			ret  z
			ld   hl, _gpx                   // Two cells or less, on both axes
			ld   a, (_hs_x)
			add  a, 2
			sub  (hl)
			cp   5
			ret  nc
			ld   hl, _gpy
			ld   a, (_hs_y)
			add  a, 2
			sub  (hl)
			cp   5
			ret  nc

			ld   a, (_hs_t)
		#ifdef ACTIVATE_SCRIPTING
				ld   (_hotspot_t), a
		#endif
		#ifndef DEACTIVATE_OBJECTS
				ld   hl, PL_OBJS
				cp   1
				jr   z, hotspot_adds
		#endif
		#ifndef DEACTIVATE_KEYS
				ld   hl, PL_KEYS
				cp   2
				jr   z, hotspot_adds
		#endif
			cp   3
			jr   nz, hotspot_got
			ld   hl, PL_LIFE
			ld   a, (hl)
			add  a, PLAYER_REFILL
			ld   (hl), a
			cp   PLAYER_LIFE
			jr   c, hotspot_got
			ld   (hl), PLAYER_LIFE
			jr   hotspot_got
		.hotspot_adds
			inc  (hl)
		.hotspot_got

			xor  a
			ld   (_hs_t), a
			inc  a
			ld   (_hud_dirty), a
			call room_flag
			ld   a, (hl)
			or   ROOM_HOTSPOT
			ld   (hl), a
			ld   a, (_hs_x)
			srl  a
			srl  a
			ld   e, a
			ld   a, (_hs_y)
			srl  a
			srl  a
			ld   d, a
			ld   a, (_hs_under)
			call put_tile
		#ifdef MSC_GOT_SOMETHING
				ld   hl, SC_GOT_SOMETHING
				call _script
		#endif
	#endasm
}

// Is the game won?
unsigned char win_condition (void) {
	#ifdef PLAYER_NUM_OBJETOS
		if (player.objs < PLAYER_NUM_OBJETOS) {
			return 0;
		}
	#endif

	#ifdef PLAYER_NUM_PICKUPS
		if (player.pickups < PLAYER_NUM_PICKUPS) {
			return 0;
		}
	#endif

	#ifdef SCR_FIN
		if (n_pant != SCR_FIN) {
			return 0;
		}

		#ifdef PLAYER_FIN_X
			if (((gpx + 2) >> 2) != PLAYER_FIN_X || ((gpy + 2) >> 2) != PLAYER_FIN_Y) {
				return 0;
			}
		#endif
	#endif

	#if !defined (PLAYER_NUM_OBJETOS) && !defined (SCR_FIN) && !defined (PLAYER_NUM_PICKUPS)
		return 0;                       // Never. With a script, or playing and success in custom.h
	#else
		return 1;
	#endif
}

// The counters, all of them inverse, one after another. See HUD_* in definitions.h
void draw_hud (void) {
	#asm
			ld   hl, _hud_dirty
			ld   a, (hl)
			or   a
			ret  z
			ld   (hl), 0

			ld   hl, _hud_text
			ld   (hl), 0xB1                 // L
			inc  hl
			ld   a, (PL_LIFE)
			call hud_number
		#ifndef DEACTIVATE_OBJECTS
				ld   a, (PL_OBJS)
				ld   c, 0xB4                // O
				call hud_counter
		#endif
		#ifndef DEACTIVATE_KEYS
				ld   (hl), 0x80
				inc  hl
				ld   (hl), 0xB0             // K
				inc  hl
				ld   a, (PL_KEYS)
				add  a, 0x9C
				ld   (hl), a
				inc  hl
		#endif
		#ifdef ENABLE_PICKUPS
				ld   a, (PL_PICKUPS)
				ld   c, 0xA8                // C
				call hud_counter
		#endif
			ret

			// Space, letter C, and A with two digits, at HL
		.hud_counter
			ld   (hl), 0x80
			inc  hl
			ld   (hl), c
			inc  hl
		.hud_number
			ld   b, 0x9C - 1
		.hud_tens
			inc  b
			sub  10
			jr   nc, hud_tens
			add  a, 10 + 0x9C
			ld   (hl), b
			inc  hl
			ld   (hl), a
			inc  hl
	#endasm
}
