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
	player.objs = player.keys = player.pickups = 0;
	player_to_cells ();
}

#ifdef ENABLE_FANTIES
	// Fanty enit starts at en_x, en_y, still
	void fanty_init (void) {
		rdx = enit << 2;
		fanties [rdx] = en_x << 6;
		fanties [rdx + 1] = 0;
		fanties [rdx + 2] = en_y << 6;
		fanties [rdx + 3] = 0;
	}
#endif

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

	#ifdef ENABLE_PICKUPS
		pk_n = pk_left = 0;
		gp_gen = 1;
	#endif

	#ifdef ENABLE_ANIMATED_TILES
		ta_n = 0;
	#endif

	#if defined (ENABLE_PICKUPS) || defined (ENABLE_ANIMATED_TILES)
		for (gpit = 0; gpit < ROOM_TILES; gpit ++) {
			rdb = map_buff [gpit];
			if (rdb) {
				#ifdef ENABLE_PICKUPS
					if ((comportamiento_tiles [rdb] & 64) && pk_n < PICKUPS_MAX) {
						if (room_pickups [n_pant] & gp_gen) {
							map_buff [gpit] = 0;
							pk_p [pk_n] = 255;
						} else {
							pk_p [pk_n] = gpit;
							pk_left ++;
						}

						pk_n ++;
						gp_gen = gp_gen << 1;
					}
				#endif

				#ifdef ENABLE_ANIMATED_TILES
					if (rdb >= ENABLE_ANIMATED_TILES && (rdb < TILE_BOX || rdb > TILE_HOTSPOTS + 2) && ta_n < TILANIM_PERIOD) {
						ta_p [ta_n] = gpit;
						ta_n ++;
					}
				#endif
			}
		}
	#endif

	// From tiles to cells. en_1 = where it ends, en_1 and en_2 in order
	rdc = 1;
	for (enit = 0; enit < MAX_ENEMS; enit ++) {
		enems_get ();

		#ifndef RESPAWN_ON_ENTER
			if (rda & rdc) {
				#ifdef RANDOM_RESPAWN
					if (en_t && en_t != EN_PLATFORM) {
						en_t = EN_DEAD;
					}
				#else
					en_t = 0;
				#endif
			}

			rdc = rdc << 1;
		#endif

		en_x = en_x << 2;
		en_y = en_y << 2;
		en_2 = en_1 << 2;

		#ifdef ENABLE_FANTIES
			fanty_init ();
		#endif

		#ifdef PLAYER_CAN_FIRE
			#if ENEMS_LIFE_GAUGE > 1
				en_life [enit] = ENEMS_LIFE_GAUGE;
			#endif
		#endif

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

	#ifdef MSC_ENTERING
		script_entering ();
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
	#ifdef PLAYER_MOGGY_STYLE
		player.vx = -player.vx;
		player.vy = -player.vy;
	#else
		player.vy = -PLAYER_MAX_VY_SALTANDO;
		player.saltando = 0;
	#endif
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

#ifdef PLAYER_PUSH_BOXES
	// If there is a box in tile cx1, cy1, move it to rdx, rdy, if there is nothing
	void push_box (void) {
		if (map_buff [(cy1 << 3) + cx1] != TILE_BOX || rdx >= ROOM_W || rdy >= ROOM_H) {
			return;
		}

		rda = (rdy << 3) + rdx;
		if (map_attr [rda] || map_buff [rda] >= TILE_HOTSPOTS) {
			return;
		}

		// Not over an enemy
		for (gpit = 0; gpit < 8 * MAX_ENEMS; gpit += 8) {
			if (enems [gpit] && enems [gpit] < EN_BOOM) {
				rda = enems [gpit + 3] + 3 - (rdx << 2);
				rdb = enems [gpit + 4] + 3 - (rdy << 2);
				if (rda < 7 && rdb < 7) {
					return;
				}
			}
		}

		#ifdef MSC_TILE_PUSHED
			sc_pushed = 1;
			moved_tile = map_buff [(rdy << 3) + rdx];
			moved_x = rdx;
			moved_y = rdy;
		#endif

		set_map_tile (cx1, cy1, 0, comportamiento_tiles [0]);
		set_map_tile (rdx, rdy, TILE_BOX, comportamiento_tiles [TILE_BOX]);
	}
#endif

#ifdef PLAYER_CAN_FIRE
	void fire_bullet (void) {
		for (gpit = 0; gpit < 8 * MAX_BULLETS; gpit += 8) {
			if (bullets [gpit] == 0) {
				rdx = gpx + 4;
				rdy = gpy + PLAYER_BULLET_Y_OFFSET;
				rda = PLAYER_BULLET_SPEED;
				rdb = 0;

				#ifdef PLAYER_MOGGY_STYLE
					if (player.facing == 2) {
						rdx = gpx - 1;
						rda = -PLAYER_BULLET_SPEED;
					} else if (player.facing) {
						rdx = gpx + 1;
						rda = 0;
						if (player.facing == 4) {
							rdy = gpy - 1;
							rdb = -PLAYER_BULLET_SPEED;
						} else {
							rdy = gpy + 4;
							rdb = PLAYER_BULLET_SPEED;
						}
					}
				#else
					if (player.facing) {
						rdx = gpx - 1;
						rda = -PLAYER_BULLET_SPEED;
					}
				#endif

				bullets [gpit] = 1;
				bullets [gpit + 1] = rdx;
				bullets [gpit + 2] = rdy;
				bullets [gpit + 3] = rda;
				bullets [gpit + 4] = rdb;
				bullets_check ();
				return;
			}
		}
	}

	// Bullet gpit at rdx, rdy is lost if it is out of the room or in an obstacle
	void bullets_check (void) {
		if (rdx >= 32 || rdy >= ROOM_ROWS || (attr (rdx >> 2, rdy >> 2) & 8)) {
			bullets [gpit] = 0;
		}
	}

	void bullets_move (void) {
		for (gpit = 0; gpit < 8 * MAX_BULLETS; gpit += 8) {
			if (bullets [gpit]) {
				rdx = bullets [gpit + 1] + bullets [gpit + 3];
				rdy = bullets [gpit + 2] + bullets [gpit + 4];
				bullets [gpit + 1] = rdx;
				bullets [gpit + 2] = rdy;
				bullets_check ();
			}
		}
	}
#endif

#ifdef ENABLE_ANIMATED_TILES
	// One tile per step at most, and only if there is nothing else to draw
	void tilanims_do (void) {
		rda = maincounter & (TILANIM_PERIOD - 1);
		if (rda < ta_n && upd_n == 0) {
			rda = ta_p [rda];
			rdb = map_buff [rda];
			// It may have become something else
			if (rdb >= ENABLE_ANIMATED_TILES && (rdb < TILE_BOX || rdb > TILE_HOTSPOTS + 2)) {
				rdb = rdb ^ 1;
				_t = rdb;
				set_map_tile (rda & 7, rda >> 3, _t, comportamiento_tiles [_t]);
			}
		}
	}
#endif

#ifdef ENABLE_PICKUPS
	// The centre of the player is in tile cx1, cy1, which is a pick-up
	void get_pickup (void) {
		rda = (cy1 << 3) + cx1;
		gp_gen = 1;
		for (gpit = 0; gpit < pk_n; gpit ++) {
			if (pk_p [gpit] == rda) {
				pk_p [gpit] = 255;
				pk_left --;
				room_pickups [n_pant] |= gp_gen;
			}

			gp_gen = gp_gen << 1;
		}

		player.pickups ++;
		set_map_tile (cx1, cy1, 0, comportamiento_tiles [0]);
		hud_dirty = 1;
	}
#endif

#ifdef PLAYER_MOGGY_STYLE
	// Vertical axis in top view, as the horizontal one. The box is 2x2 cells,
	// in the middle of the player
	void move_vertical (void) {
		if ((pad0 & sp_UP) == 0) {
			#ifndef FAKE_SIDE_VIEW
				player.facing = 4;
			#endif
			player.vy -= PLAYER_AX;
			if (player.vy < -PLAYER_MAX_VX) {
				player.vy = -PLAYER_MAX_VX;
			}
		} else if ((pad0 & sp_DOWN) == 0) {
			#ifndef FAKE_SIDE_VIEW
				player.facing = 6;
			#endif
			player.vy += PLAYER_AX;
			if (player.vy > PLAYER_MAX_VX) {
				player.vy = PLAYER_MAX_VX;
			}
		} else if (player.vy > 0) {
			player.vy -= PLAYER_RX;
			if (player.vy < 0) {
				player.vy = 0;
			}
		} else if (player.vy < 0) {
			player.vy += PLAYER_RX;
			if (player.vy > 0) {
				player.vy = 0;
			}
		}

		player.y += player.vy;
		if (player.y < 0) {
			player.y = 0;
		}

		if (player.y > MAX_GPY * 64) {
			player.y = MAX_GPY * 64;
		}

		gpy = player.y >> 6;

		if (player.vy) {
			cx1 = (gpx + 1) >> 2;
			cx2 = (gpx + 2) >> 2;
			if (player.vy < 0) {
				cy1 = (gpy + 1) >> 2;
				rdy = cy1 - 1;
			} else {
				cy1 = (gpy + 2) >> 2;
				rdy = cy1 + 1;
			}

			if ((attr (cx1, cy1) | attr (cx2, cy1)) & 8) {
				if (player.vy < 0) {
					gpy = (cy1 << 2) + 3;
				} else {
					gpy = (cy1 << 2) - 3;
				}

				player.vy = 0;
				player.y = gpy << 6;

				#ifndef DEACTIVATE_KEYS
					open_lock ();
					if (cx1 != cx2) {
						rdc = cx1;
						cx1 = cx2;
						open_lock ();
						cx1 = rdc;
					}
				#endif

				#ifdef PLAYER_PUSH_BOXES
					cx1 = (gpx + 2) >> 2;
					rdx = cx1;
					push_box ();
				#endif
			}
		}
	}
#else
	// Vertical axis in side view
	void move_vertical (void) {
		feet = gpy + 4;

		#ifdef PLAYER_HAS_JETPAC
			if ((pad0 & BUTTON_JUMP) != BUTTON_JUMP) {
				player.vy -= PLAYER_INCR_JETPAC;
				if (player.vy < -PLAYER_MAX_VY_JETPAC - PLAYER_G) {
					player.vy = -PLAYER_MAX_VY_JETPAC - PLAYER_G;
				}
			}
		#endif

		#ifdef PLAYER_HAS_JUMP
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
		#endif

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
				rda = (attr (cx1, cy1) | attr (cx2, cy1)) & 12;
				if (rda) {
					player.possee = 1;
				}

				if (cy1 == ROOM_H && y_pant == MAP_H - 1) {
					player.possee = 1;
				}

				if (player.possee) {
					player.vy = 0;
					player.y = gpy << 6;

					#ifdef JUMP_DOWN_PLATFORM
						// One cell into the platform, it does not stop the player any more
						if (rda == 4 && (pad0 & sp_DOWN) == 0) {
							player.possee = 0;
							player.y += 64;
							gpy ++;
						}
					#endif
				}
			}
		}
	}
#endif

// The player is 4x4 cells. It collides with a box two cells wide, in the middle:
// columns gpx + 1 and gpx + 2. In side view, rows gpy to gpy + 3.
void move (void) {
	move_vertical ();

	// Horizontal

	if ((pad0 & sp_LEFT) == 0) {
		#ifdef PLAYER_MOGGY_STYLE
			player.facing = 2;
		#else
			player.facing = 4;
		#endif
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
		cy1 = (gpy + BOX_TOP) >> 2;
		cy2 = (gpy + BOX_BOTTOM) >> 2;
		if (player.vx < 0) {
			cx1 = (gpx + 1) >> 2;
			rdx = cx1 - 1;
		} else {
			cx1 = (gpx + 2) >> 2;
			rdx = cx1 + 1;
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

			#ifdef PLAYER_PUSH_BOXES
				cy1 = (gpy + 2) >> 2;
				rdy = cy1;
				push_box ();
			#endif
		}
	}

	// The tile in the centre

	cx1 = (gpx + 2) >> 2;
	cy1 = (gpy + 2) >> 2;
	#if defined (ENABLE_PICKUPS) || !defined (DEACTIVATE_EVIL_TILE)
		rda = attr (cx1, cy1);
	#endif

	#ifndef DEACTIVATE_EVIL_TILE
		if (rda & 1) {
			player_hit ();
		}
	#endif

	#ifdef ENABLE_PICKUPS
		if (rda & 64) {
			get_pickup ();
		}
	#endif

	#ifdef PLAYER_CAN_FIRE
		if ((pad_this_frame & BUTTON_FIRE) == 0) {
			fire_bullet ();
		}
	#endif
}

// Cell of the spriteset
// Side view: 0-3 facing right, 4-7 facing left. 0, 1, 2 walk, 3 air.
// Top view: 0-1 right, 2-3 left, 4-5 up, 6-7 down
void player_frame (void) {
	#ifdef PLAYER_CUSTOM_FRAME
		rda = player_custom_frame ();
	#else
		#ifdef PLAYER_MOGGY_STYLE
			rda = player.facing;
			if (player.vx || player.vy) {
				rda += ((gpx + gpy) >> 1) & 1;
			}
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
	#ifdef PLAYER_WRAP_X
		if (player.x == 0 && player.vx < 0) {
			gpx = MAX_GPX;
			player.x = MAX_GPX * 64;
		} else if (player.x == MAX_GPX * 64 && player.vx > 0) {
			gpx = 0;
			player.x = 0;
		}
	#elif MAP_W > 1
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
	#endif

	if (player.y == 0 && player.vy < 0) {
		if (y_pant
		#ifdef ENABLE_CUSTOM_FLICK
				&& flick_up ()
		#endif
			) {
			y_pant --; n_pant -= MAP_W;
			gpy = MAX_GPY;
			player.y = MAX_GPY * 64;
			#ifndef PLAYER_MOGGY_STYLE
				player.vy = -PLAYER_MAX_VY_SALTANDO;
			#endif
		} else {
			player.vy = 0;
		}
	}
	#if MAP_H > 1
		else if (player.y == MAX_GPY * 64 && player.vy > 0) {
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
	#endif
}

#ifndef PLAYER_MOGGY_STYLE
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
#endif

void enem_dies (void) {
	#ifdef MSC_KILLED
		sc_killed ++;
	#endif

	#ifdef MSC_KILLS_ENEMY
		script (SC_KILLS_ENEMY);
	#endif

	#ifndef RESPAWN_ON_ENTER
		room_flags [n_pant] |= 1 << enit;
	#endif
	en_t = EN_BOOM;
	en_m = 4;                           // Steps to show it
}

#ifndef PLAYER_MOGGY_STYLE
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
#endif

// The player touches enemy en_*
void enem_touched (void) {
	// Once per collision, not in every step of it
	#ifdef MSC_ENEMY_TOUCHED
		rda = maincounter - sc_touch [enit];
		sc_touch [enit] = maincounter;
		if (rda != 1) {
			script (SC_ENEMY_TOUCHED);
		}
	#endif

	#if defined (PLAYER_KILLS_ENEMIES) && !defined (PLAYER_MOGGY_STYLE)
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

#ifdef PLAYER_CAN_FIRE
	// A bullet hits enemy en_*
	void enem_shot (void) {
		#if ENEMS_LIFE_GAUGE > 1
			en_life [enit] --;
			if (en_life [enit]) {
				return;
			}

			en_life [enit] = ENEMS_LIFE_GAUGE;
		#endif

		enem_dies ();
	}
#endif

#ifdef RANDOM_RESPAWN
	// Now and then, dead enemy enit comes back as a fanty, from the side which is
	// farther from the player
	void fanty_appears (void) {
		if ((rand () & 63) == 0) {
			en_t = EN_FANTY;
			en_x = gpx < 14 ? MAX_GPX : 0;
			en_y = cam_y + (rand () & 15);
			fanty_init ();
		}
	}
#endif

#ifdef ENABLE_FANTIES
	// Fanty enit flies to the player
	void fanty_do (void) {
		#asm
				ld   a, (_enit)
				add  a, a
				add  a, a
				add  a, a
				ld   c, a
				ld   b, 0
				ld   hl, _fanties
				add  hl, bc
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
	// Enemy en_* has just moved. If it is in an obstacle, back and turn around
	void enems_obstacle (void) {
		if (en_v) {
			rdx = en_x >> 2;
			rdy = (en_m == 1 ? en_y + 3 : en_y) >> 2;
		} else {
			rdx = (en_m == 1 ? en_x + 3 : en_x) >> 2;
			rdy = en_y >> 2;
		}

		if (attr (rdx, rdy) & 8) {
			if (en_v) {
				en_y -= en_m;
			} else {
				en_x -= en_m;
			}

			en_next = -en_m;
			en_moved = 0;
			en_m = en_next;
		}
	}
#endif

// Move the enemies, and see what they do to the player, who has moved already
void enems_move (void) {
	#ifdef ENABLE_FANTIES
		fanty_a = FANTY_A;
		fanty_na = -FANTY_A;
		if (attr ((gpx + 2) >> 2, (gpy + 2) >> 2) & 2) {
			// The player is hidden
			fanty_a = -FANTY_A;
			fanty_na = FANTY_A;
		}
	#endif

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

		#ifdef PLAYER_PUSH_BOXES
				call _enems_obstacle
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

	#ifdef ACTIVATE_SCRIPTING
		hotspot_t = hs_t;
	#endif

	hs_t = 0;
	room_flags [n_pant] |= ROOM_HOTSPOT;
	set_map_tile (hs_x >> 2, hs_y >> 2, hs_under, comportamiento_tiles [hs_under]);
	hud_dirty = 1;

	#ifdef MSC_GOT_SOMETHING
		script (SC_GOT_SOMETHING);
	#endif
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

	#ifdef ENABLE_PICKUPS
		hud_text [HUD_PICKUPS - 1] = 0x80;
		hud_text [HUD_PICKUPS] = 0xA8;  // C
		rda = HUD_PICKUPS + 1;
		hud_number (player.pickups);
	#endif
}
