// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// engine.h
// Rooms, camera, player, enemies and hotspots.

// Behaviour at tile coordinates. Outside the room, 0
unsigned char attr (unsigned char x, unsigned char y) {
	#asm
			ld   hl, 2
			add  hl, sp
			ld   a, (hl)                    // y
			inc  hl
			inc  hl
			ld   c, (hl)                    // x
			ld   hl, 0
			cp   ROOM_H
			ret  nc
			add  a, a
			add  a, a
			add  a, a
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
	rdb = (y << 3) + x;
	map_buff [rdb] = t;
	map_attr [rdb] = n;
	zx81_set_tile (x, y, t);
}

void adjust_camera (void) {
	gpit = CAM_SPEED; while (gpit --) {
		if (gpy < cam_y + CAM_TOP) { if (cam_y) cam_y --; }
		else if (gpy > cam_y + CAM_BOTTOM) { if (cam_y < MAX_CAM_Y) cam_y ++; }
	}
}

// Camera on the player, at once
void reset_camera (void) {
	if (gpy < CAM_TOP) {
		cam_y = 0;
	} else {
		cam_y = gpy - CAM_TOP;
		if (cam_y > MAX_CAM_Y) {
			cam_y = MAX_CAM_Y;
		}
	}
}

void player_to_cells (void) {
	gpx = player.x >> 6;
	gpy = player.y >> 6;
}

void init_player (void) {
	n_pant = SCR_INICIO;
	x_pant = SCR_INICIO % MAP_W;
	y_pant = SCR_INICIO / MAP_W;
	player.x = PLAYER_INI_X << 8;
	player.y = PLAYER_INI_Y << 8;
	player.vx = player.vy = 0;
	player.saltando = player.cont_salto = 0;
	player.facing = 0;
	player.possee = 1;
	player.estado = EST_NORMAL;
	player.ct_estado = 0;
	player.life = PLAYER_LIFE;
	player.objs = player.keys = 0;
	player_to_cells ();
}

void draw_scr (void) {
	zx81_forget ();

	enems [0] = enems [8] = enems [16] = 0;
	hs_t = 0;
	zx81_unpack_room ();

	rda = room_flags [n_pant];
	#ifndef DEACTIVATE_KEYS
		if (rda & ROOM_LOCK) {
			zx81_no_lock ();
		}
	#endif

	if (rda & ROOM_HOTSPOT) {
		hs_t = 0;
	}

	if (hs_t) {
		rdb = (hs_y << 3) + hs_x;
		hs_under = map_buff [rdb];
		map_buff [rdb] = TILE_HOTSPOTS + (hs_t == 3 ? 0 : hs_t);
		hs_x = hs_x << 2;
		hs_y = hs_y << 2;
	}

	// From tiles to cells. en_1 = where it ends, en_1 and en_2 in order
	rdc = 1;
	for (enit = 0; enit < MAX_ENEMS; enit ++) {
		enems_get ();

		#ifndef RESPAWN_ON_ENTER
			if (rda & rdc) {
				en_t = 0;
			}

			rdc = rdc << 1;
		#endif

		en_x = en_x << 2;
		en_y = en_y << 2;
		en_2 = en_1 << 2;
		if (en_v) {
			en_1 = en_y;
		} else {
			en_1 = en_x;
		}

		en_m = 1;
		if (en_1 > en_2) {
			en_m = 255;
			rdb = en_1;
			en_1 = en_2;
			en_2 = rdb;
		}

		enems_put ();
		sprites [enit + 1].f = SPR_HIDDEN;
	}

	en_ct = 0;

	zx81_draw_room ();
	reset_camera ();
	on_pant = n_pant;

	#ifdef ENABLE_CUSTOM_CODE
		entering_screen ();
	#endif
}

void player_hit (void) {
	if (player.estado == EST_PARP) {
		return;
	}

	if (player.life) {
		player.life --;
	}

	player.estado = EST_PARP;
	player.ct_estado = PLAYER_FLICKERS;
	player.vy = -PLAYER_MAX_VY_SALTANDO;
	player.saltando = 0;
	hud_dirty = 1;

	#ifdef ENABLE_CUSTOM_CODE
		player_was_hit ();
	#endif
}

#ifndef DEACTIVATE_KEYS
	// Open tile cx1, cy1 if it is a lock and there are keys
	void open_lock (void) {
		if (player.keys && map_buff [(cy1 << 3) + cx1] == TILE_LOCK) {
			player.keys --;
			room_flags [n_pant] |= ROOM_LOCK;
			set_map_tile (cx1, cy1, 0, comportamiento_tiles [0]);
			hud_dirty = 1;
		}
	}
#endif

// The player is 4x4 cells. It collides with a box two cells wide, in the middle:
// columns gpx + 1 and gpx + 2, rows gpy to gpy + 3.
void move (void) {

	// Vertical

	feet = gpy + 4;

	if ((pad0 & BUTTON_JUMP) != BUTTON_JUMP) {
		if (player.saltando == 0) {
			if (player.possee) {
				player.saltando = 1;
				player.cont_salto = 0;
				player.vy = -PLAYER_VY_INICIAL_SALTO;
			}
		} else if (player.cont_salto < PLAYER_JUMP_STEPS) {
			player.vy -= PLAYER_INCR_SALTO;
			if (player.vy < -PLAYER_MAX_VY_SALTANDO) {
				player.vy = -PLAYER_MAX_VY_SALTANDO;
			}

			player.cont_salto ++;
		}
	} else {
		player.saltando = 0;
	}

	player.vy += PLAYER_G;
	if (player.vy > PLAYER_MAX_VY_CAYENDO) {
		player.vy = PLAYER_MAX_VY_CAYENDO;
	}

	player.y += player.vy;
	if (player.y < 0) {
		player.y = 0;
	}

	if (player.y > MAX_GPY * 64) {
		player.y = MAX_GPY * 64;
	}

	gpy = player.y >> 6;

	cx1 = (gpx + 1) >> 2;
	cx2 = (gpx + 2) >> 2;
	player.possee = 0;

	if (player.vy < 0) {
		cy1 = gpy >> 2;
		if ((attr (cx1, cy1) | attr (cx2, cy1)) & 8) {
			player.vy = 0;
			player.cont_salto = PLAYER_JUMP_STEPS;
			gpy = (cy1 + 1) << 2;
			player.y = gpy << 6;
		}
	} else {
		if (gpy & 3) {
			// Partly into the next row of tiles
			cy1 = (gpy + 3) >> 2;
			rda = attr (cx1, cy1) | attr (cx2, cy1);
			if ((rda & 8) || ((rda & 4) && ((feet - 1) >> 2) < cy1)) {
				gpy = (cy1 - 1) << 2;
			}
		}

		if ((gpy & 3) == 0) {
			// Aligned: what's under?
			cy1 = (gpy >> 2) + 1;
			if ((attr (cx1, cy1) | attr (cx2, cy1)) & 12) {
				player.possee = 1;
			}

			if (cy1 == ROOM_H && y_pant == MAP_H - 1) {
				player.possee = 1;
			}

			if (player.possee) {
				player.vy = 0;
				player.y = gpy << 6;
			}
		}
	}

	// Horizontal

	if ((pad0 & sp_LEFT) == 0) {
		player.facing = 4;
		player.vx -= PLAYER_AX;
		if (player.vx < -PLAYER_MAX_VX) {
			player.vx = -PLAYER_MAX_VX;
		}
	} else if ((pad0 & sp_RIGHT) == 0) {
		player.facing = 0;
		player.vx += PLAYER_AX;
		if (player.vx > PLAYER_MAX_VX) {
			player.vx = PLAYER_MAX_VX;
		}
	} else if (player.vx > 0) {
		player.vx -= PLAYER_RX;
		if (player.vx < 0) {
			player.vx = 0;
		}
	} else if (player.vx < 0) {
		player.vx += PLAYER_RX;
		if (player.vx > 0) {
			player.vx = 0;
		}
	}

	player.x += player.vx;
	if (player.x < 0) {
		player.x = 0;
	}

	if (player.x > MAX_GPX * 64) {
		player.x = MAX_GPX * 64;
	}

	gpx = player.x >> 6;

	if (player.vx) {
		cy1 = gpy >> 2;
		cy2 = (gpy + 3) >> 2;
		if (player.vx < 0) {
			cx1 = (gpx + 1) >> 2;
		} else {
			cx1 = (gpx + 2) >> 2;
		}

		if ((attr (cx1, cy1) | attr (cx1, cy2)) & 8) {
			if (player.vx < 0) {
				gpx = (cx1 << 2) + 3;
			} else {
				gpx = (cx1 << 2) - 3;
			}

			player.vx = 0;
			player.x = gpx << 6;

			#ifndef DEACTIVATE_KEYS
				open_lock ();
				if (cy1 != cy2) {
					cy1 = cy2;
					open_lock ();
				}
			#endif
		}
	}

	#ifndef DEACTIVATE_EVIL_TILE
		if (attr ((gpx + 2) >> 2, (gpy + 2) >> 2) & 1) {
			player_hit ();
		}
	#endif
}

// Cell of the spriteset: 0-3 facing right, 4-7 facing left. 0, 1, 2 walk, 3 air.
void player_frame (void) {
	#ifdef PLAYER_CUSTOM_FRAME
		rda = player_custom_frame ();
	#else
		if (player.possee == 0) {
			rda = 3;
		} else if (player.vx == 0) {
			rda = 0;
		} else {
			rda = (gpx >> 1) & 3;
			if (rda == 3) {
				rda = 1;
			}
		}

		rda += player.facing;
	#endif

	if (player.estado == EST_PARP) {
		if (maincounter & 1) {
			rda = SPR_HIDDEN;
		}

		player.ct_estado --;
		if (player.ct_estado == 0) {
			player.estado = EST_NORMAL;
		}
	}

	sprites [SPR_PLAYER].x = gpx;
	sprites [SPR_PLAYER].y = gpy;
	sprites [SPR_PLAYER].f = rda;
}

// Leave the room when the player pushes against its limits
void flick_screen (void) {
	if (player.x == 0 && player.vx < 0) {
		if (x_pant
		#ifdef ENABLE_CUSTOM_FLICK
				&& flick_left ()
		#endif
			) {
			x_pant --; n_pant --;
			gpx = MAX_GPX;
			player.x = MAX_GPX * 64;
		}
	} else if (player.x == MAX_GPX * 64 && player.vx > 0) {
		if (x_pant < MAP_W - 1
		#ifdef ENABLE_CUSTOM_FLICK
				&& flick_right ()
		#endif
			) {
			x_pant ++; n_pant ++;
			gpx = 0;
			player.x = 0;
		}
	}

	if (player.y == 0 && player.vy < 0) {
		if (y_pant
		#ifdef ENABLE_CUSTOM_FLICK
				&& flick_up ()
		#endif
			) {
			y_pant --; n_pant -= MAP_W;
			gpy = MAX_GPY;
			player.y = MAX_GPY * 64;
			player.vy = -PLAYER_MAX_VY_SALTANDO;
		} else {
			player.vy = 0;
		}
	} else if (player.y == MAX_GPY * 64 && player.vy > 0) {
		if (y_pant < MAP_H - 1
		#ifdef ENABLE_CUSTOM_FLICK
				&& flick_down ()
		#endif
			) {
			y_pant ++; n_pant += MAP_W;
			gpy = 0;
			player.y = 0;
		}
	}
}

// Carry the player sideways, unless there's a wall
void platform_carries (void) {
	cx1 = (en_m == 1 ? gpx + 3 : gpx) >> 2;
	if (((attr (cx1, gpy >> 2) | attr (cx1, (gpy + 3) >> 2)) & 8) == 0) {
		gpx += en_m;
		if (gpx > MAX_GPX) {
			gpx -= en_m;
		}

		player.x = gpx << 6;
	}
}

void enem_dies (void) {
	#ifndef RESPAWN_ON_ENTER
		room_flags [n_pant] |= 1 << enit;
	#endif
	en_t = EN_BOOM;
	en_m = 4;                           // Steps to show it
}

// The player is over platform en_*, or under it: does it hold them?
void platform_do (void) {
	// Not under its top before, and under it now (or was on it, and it has gone down)
	if (player.vy >= 0 && feet <= en_old_y
		&& (gpy + 4 >= en_y || (gpy + 5 == en_y && player.possee == 0))
		) {
		gpy = en_y - 4;
		player.y = gpy << 6;
		player.vy = 0;
		player.possee = 1;
		if (en_moved && en_v == 0) {
			platform_carries ();
		}
	}
}

// The player touches enemy en_*
void enem_touched (void) {
	#ifdef PLAYER_KILLS_ENEMIES
		if (player.vy > 0 && gpy < en_y
		#ifdef PLAYER_MIN_KILLABLE
				&& en_t >= PLAYER_MIN_KILLABLE
		#endif
			) {
			enem_dies ();
			player.vy = -PLAYER_MAX_VY_SALTANDO;
			player.saltando = 1;
			player.cont_salto = PLAYER_JUMP_STEPS;
			return;
		}
	#endif

	player_hit ();
}

// Move the enemies, and see what they do to the player, who has moved already
void enems_move (void) {
	#asm
			ld   hl, _en_ct
			inc  (hl)
			ld   hl, _sprites + 21          // The first is the player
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
			xor  a
			ld   (_en_t), a
			jp   enems_done

		.enems_alive
			ld   a, (_en_y)
			ld   (_en_old_y), a
			xor  a
			ld   (_en_moved), a
			ld   a, (_en_m)
			ld   (_en_next), a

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
			ld   a, (_en_2)
			ld   c, a
			ld   a, (_en_1)
			ld   b, a
			cp   c
			jr   z, enems_touch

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

			// Near the player? Two cells or less
		.enems_touch
			ld   a, (_en_x)
			ld   c, a
			ld   a, (_gpx)
			add  a, 2
			sub  c
			cp   5
			jr   nc, enems_turn
			ld   a, (_en_t)
			cp   EN_PLATFORM
			jr   nz, enems_touch_y
			call _platform_do
			jr   enems_turn
		.enems_touch_y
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
			or   a
			ld   b, SPR_HIDDEN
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
			ld   de, 21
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
	if (hs_t == 0) {
		return;
	}

	rdx = hs_x + 2 - gpx;
	rdy = hs_y + 2 - gpy;
	if (rdx > 4 || rdy > 4) {
		return;
	}

	#ifndef DEACTIVATE_OBJECTS
		if (hs_t == 1) {
			player.objs ++;
		}
	#endif

	#ifndef DEACTIVATE_KEYS
		if (hs_t == 2) {
			player.keys ++;
		}
	#endif

	if (hs_t == 3) {
		player.life += PLAYER_REFILL;
		if (player.life > PLAYER_LIFE) {
			player.life = PLAYER_LIFE;
		}
	}

	hs_t = 0;
	room_flags [n_pant] |= ROOM_HOTSPOT;
	set_map_tile (hs_x >> 2, hs_y >> 2, hs_under, comportamiento_tiles [hs_under]);
	hud_dirty = 1;
}

// Is the game won?
unsigned char win_condition (void) {
	#ifdef PLAYER_NUM_OBJETOS
		if (player.objs < PLAYER_NUM_OBJETOS) {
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

	#if !defined (PLAYER_NUM_OBJETOS) && !defined (SCR_FIN)
		return 0;                       // Never. Set playing and success in custom.h
	#endif

	return 1;
}

// Two digits, inverse, at position rda of the HUD
void __FASTCALL__ hud_number (unsigned char n) {
	#asm
			ld   a, l
			ld   b, 0x9C - 1
		.hud_tens
			inc  b
			sub  10
			jr   nc, hud_tens
			add  a, 10 + 0x9C
			ld   c, a
			ld   a, (_rda)
			ld   e, a
			ld   d, 0
			ld   hl, _hud_text
			add  hl, de
			ld   (hl), b
			inc  hl
			ld   (hl), c
	#endasm
}

void draw_hud (void) {
	if (hud_dirty == 0) {
		return;
	}

	hud_dirty = 0;

	hud_text [HUD_LIFE] = 0xB1;         // Inverse L
	rda = HUD_LIFE + 1;
	hud_number (player.life);

	#ifndef DEACTIVATE_OBJECTS
		hud_text [HUD_OBJECTS - 1] = 0x80;
		hud_text [HUD_OBJECTS] = 0xB4;  // O
		rda = HUD_OBJECTS + 1;
		hud_number (player.objs);
	#endif

	#ifndef DEACTIVATE_KEYS
		hud_text [HUD_KEYS - 1] = 0x80;
		hud_text [HUD_KEYS] = 0xB0;     // K
		hud_text [HUD_KEYS + 1] = 0x9C + player.keys;
	#endif
}
