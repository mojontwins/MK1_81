// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// engine.h
// Rooms, camera and player.

// Behaviour at tile coordinates. Outside the room, 0
unsigned char attr (unsigned char x, unsigned char y) {
	if (x >= ROOM_W || y >= ROOM_H) return 0;
	return map_attr [(y << 3) + x];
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
	if (gpy < CAM_TOP) cam_y = 0;
	else {
		cam_y = gpy - CAM_TOP;
		if (cam_y > MAX_CAM_Y) cam_y = MAX_CAM_Y;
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
	player_to_cells ();
}

void draw_scr (void) {
	zx81_forget ();
	zx81_draw_room ();
	reset_camera ();
	on_pant = n_pant;
	#ifdef ENABLE_CUSTOM_CODE
		entering_screen ();
	#endif
}

#ifndef DEACTIVATE_EVIL_TILE
	void player_hit (void) {
		if (player.estado == EST_PARP) return;
		if (player.life) player.life --;
		player.estado = EST_PARP;
		player.ct_estado = PLAYER_FLICKERS;
		player.vy = -PLAYER_MAX_VY_SALTANDO;
		player.saltando = 0;
		#ifdef ENABLE_CUSTOM_CODE
			player_was_hit ();
		#endif
	}
#endif

// The player is 4x4 cells. It collides with a box two cells wide, in the middle:
// columns gpx + 1 and gpx + 2, rows gpy to gpy + 3.
void move (void) {

	// Vertical. rdb = lowest row before moving

	rdb = gpy + 3;

	if ((pad0 & BUTTON_JUMP) != BUTTON_JUMP) {
		if (player.saltando == 0) {
			if (player.possee) {
				player.saltando = 1;
				player.cont_salto = 0;
				player.vy = -PLAYER_VY_INICIAL_SALTO;
			}
		} else if (player.cont_salto < PLAYER_JUMP_STEPS) {
			player.vy -= PLAYER_INCR_SALTO;
			if (player.vy < -PLAYER_MAX_VY_SALTANDO) player.vy = -PLAYER_MAX_VY_SALTANDO;
			player.cont_salto ++;
		}
	} else player.saltando = 0;

	player.vy += PLAYER_G;
	if (player.vy > PLAYER_MAX_VY_CAYENDO) player.vy = PLAYER_MAX_VY_CAYENDO;

	player.y += player.vy;
	if (player.y < 0) player.y = 0;
	if (player.y > MAX_GPY * 64) player.y = MAX_GPY * 64;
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
			if ((rda & 8) || ((rda & 4) && (rdb >> 2) < cy1)) gpy = (cy1 - 1) << 2;
		}
		if ((gpy & 3) == 0) {
			// Aligned: what's under?
			cy1 = (gpy >> 2) + 1;
			if ((attr (cx1, cy1) | attr (cx2, cy1)) & 12) player.possee = 1;
			if (cy1 == ROOM_H && y_pant == MAP_H - 1) player.possee = 1;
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
		if (player.vx < -PLAYER_MAX_VX) player.vx = -PLAYER_MAX_VX;
	} else if ((pad0 & sp_RIGHT) == 0) {
		player.facing = 0;
		player.vx += PLAYER_AX;
		if (player.vx > PLAYER_MAX_VX) player.vx = PLAYER_MAX_VX;
	} else if (player.vx > 0) {
		player.vx -= PLAYER_RX;
		if (player.vx < 0) player.vx = 0;
	} else if (player.vx < 0) {
		player.vx += PLAYER_RX;
		if (player.vx > 0) player.vx = 0;
	}

	player.x += player.vx;
	if (player.x < 0) player.x = 0;
	if (player.x > MAX_GPX * 64) player.x = MAX_GPX * 64;
	gpx = player.x >> 6;

	if (player.vx) {
		cy1 = gpy >> 2;
		cy2 = (gpy + 3) >> 2;
		if (player.vx < 0) cx1 = (gpx + 1) >> 2; else cx1 = (gpx + 2) >> 2;
		if ((attr (cx1, cy1) | attr (cx1, cy2)) & 8) {
			if (player.vx < 0) gpx = (cx1 << 2) + 3; else gpx = (cx1 << 2) - 3;
			player.vx = 0;
			player.x = gpx << 6;
		}
	}

	#ifndef DEACTIVATE_EVIL_TILE
		if (attr ((gpx + 2) >> 2, (gpy + 2) >> 2) & 1) player_hit ();
	#endif
}

// Cell of the spriteset: 0-3 facing right, 4-7 facing left. 0, 1, 2 walk, 3 air.
void player_frame (void) {
	#ifdef PLAYER_CUSTOM_FRAME
		rda = player_custom_frame ();
	#else
		if (player.possee == 0) rda = 3;
		else if (player.vx == 0) rda = 0;
		else {
			rda = (gpx >> 1) & 3;
			if (rda == 3) rda = 1;
		}
		rda += player.facing;
	#endif

	if (player.estado == EST_PARP) {
		if (maincounter & 1) rda = SPR_HIDDEN;
		player.ct_estado --;
		if (player.ct_estado == 0) player.estado = EST_NORMAL;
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
		} else player.vy = 0;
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

void draw_hud (void) {
	hud_text [0] = 0xB1;                // Inverse L
	hud_text [1] = 0x9C + player.life / 10;
	hud_text [2] = 0x9C + player.life % 10;
}
