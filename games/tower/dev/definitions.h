// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// Pad bits. 0 = pressed, as in MK1.
#define sp_UP                   0x01
#define sp_DOWN                 0x02
#define sp_LEFT                 0x04
#define sp_RIGHT                0x08
#define sp_FIRE                 0x80

#ifndef ROOM_W
	#define ROOM_W              8
#endif
#define ROOM_TILES              (ROOM_W * ROOM_H)
#define ROOM_ROWS               (ROOM_H * 4)
#define MAX_SCREENS             (MAP_W * MAP_H)

// Top left cell of the player: 0 to MAX_GPX, 0 to MAX_GPY
#if ROOM_W == 8
	#define MAX_GPX             28
#elif ROOM_W == 15
	#define MAX_GPX             56
	#define MAX_CAM_X           28
#elif ROOM_W == 16
	#define MAX_GPX             60
	#define MAX_CAM_X           32
#else
	#error ROOM_W should be 8, 15 or 16
#endif
#define MAX_GPY                 (ROOM_ROWS - 4)
#define MAX_CAM_Y               (ROOM_ROWS - 24)

// RAM from the top: stack, room buffer. The program must end before ROOM_BUFFER.
#define STACK_SIZE              192
#if ROOM_W == 8
	#define ROOM_BUFFER_SIZE    (33 * ROOM_ROWS + 1)
#else
	#define PIC_BYTES           796             // 33 * 24 + 1, and 3 more
	#define ROOM_BUFFER_SIZE    (2 * PIC_BYTES) // Two pictures. See zx81_wide.h
#endif
#define ROOM_BUFFER             (32768 - STACK_SIZE - ROOM_BUFFER_SIZE)

// Sprites
#define SPR_MAX                 4
#define SPR_PLAYER              0
#define SPR_HIDDEN              255

typedef struct {
	unsigned char x, y;                 // Cells, within the room
	unsigned char f;                    // Cell in the spriteset or SPR_HIDDEN
	#if ROOM_W == 8
		unsigned int adr;               // Where it was drawn. 0 = nowhere
		unsigned char bg [16];          // What was there
	#endif
} SPRITE;

#if ROOM_W == 8
	#define SPR_SIZE            21
#else
	#define SPR_SIZE            3
#endif

SPRITE sprites [SPR_MAX];

#define UPD_MAX                 8       // Tile changes per step

// Counters: "L05 O00 K0 C00"
#define HUD_LIFE                0
#ifdef DEACTIVATE_OBJECTS
	#define HUD_KEYS            4
#else
	#define HUD_OBJECTS         4
	#define HUD_KEYS            8
#endif
#ifdef DEACTIVATE_KEYS
	#define HUD_PICKUPS         HUD_KEYS
#else
	#define HUD_PICKUPS         (HUD_KEYS + 3)
#endif
#ifdef ENABLE_PICKUPS
	#define HUD_W               (HUD_PICKUPS + 3)
#else
	#define HUD_W               (HUD_PICKUPS - 1)
#endif

// Spriteset: 0 to 7 player, 8 to 15 enemies (2 cells per type, 1 to 4), then types
// 5 to 7 if they are used, and then the one for killed enemies
#ifdef ENABLE_CUSTOM_ENEMS
	#define SPR_BOOM            22
#else
	#ifdef ENABLE_FANTIES
		#define SPR_BOOM        18
	#else
		#define SPR_BOOM        16
	#endif
#endif

// Special tiles
#define TILE_BOX                14
#define TILE_LOCK               15
#define TILE_HOTSPOTS           16

// Enemies
#define MAX_ENEMS               3
#define EN_PLATFORM             4
#define EN_FANTY                5
#define EN_BOOM                 8
#define EN_DEAD                 9       // To come back as a fanty

// What has happened in each room. Bits 0 to 2: enemies killed
#define ROOM_HOTSPOT            8
#define ROOM_LOCK               16

// Rows of the player which collide with tiles sideways
#ifdef PLAYER_MOGGY_STYLE
	#define BOX_TOP             1
	#define BOX_BOTTOM          2
#else
	#define BOX_TOP             0
	#define BOX_BOTTOM          3
#endif

// Player states
#define EST_NORMAL              0
#define EST_PARP                2

typedef struct {
	signed int x, y;                    // 64 units = 1 cell
	signed int vx, vy;
	unsigned char saltando, cont_salto;
	unsigned char facing;               // 0 = right, 4 = left. Top view, 0, 2, 4, 6: right, left, up, down
	unsigned char possee;
	unsigned char estado, ct_estado;
	unsigned char life, objs, keys, pickups;
} INERCIA;

INERCIA player;

// The same, for the assembler
#define PL_X                    _player
#define PL_Y                    _player + 2
#define PL_VX                   _player + 4
#define PL_VY                   _player + 6
#define PL_SALTANDO             _player + 8
#define PL_CONT_SALTO           _player + 9
#define PL_FACING               _player + 10
#define PL_POSSEE               _player + 11
#define PL_ESTADO               _player + 12
#define PL_CT_ESTADO            _player + 13
#define PL_LIFE                 _player + 14
#define PL_OBJS                 _player + 15
#define PL_KEYS                 _player + 16
#define PL_PICKUPS              _player + 17

unsigned char gpx, gpy;                 // Player position in cells
unsigned char pad0;                     // Keys
unsigned char pad_this_frame;           // Those pressed in this step, but not in the last one
unsigned char n_pant, on_pant, x_pant, y_pant;
unsigned char cam_y;
#if ROOM_W > 8
	unsigned char cam_x;

	// The camera moves when the player is out of these columns of the screen
	#ifndef CAM_LEFT
		#define CAM_LEFT        12
		#define CAM_RIGHT       16
	#endif
#endif
unsigned char playing;
unsigned char success;
unsigned char maincounter;
unsigned char feet;                     // Row under the player before moving
unsigned char hud_dirty;

extern unsigned char map_buff [0];      // Tiles of the room. In zx81.h
unsigned char map_attr [ROOM_TILES];
unsigned char room_flags [MAX_SCREENS];

// Enemies of the room, 8 bytes each. One is copied to en_* to work with it.
extern unsigned char enems [0];
extern unsigned char en_t;              // Type. 0 = none
extern unsigned char en_v;              // Moves vertically. 2 = on both axes
extern unsigned char en_mask;           // Moves when (en_ct & en_mask) == 0
extern unsigned char en_x, en_y;        // Cells
extern unsigned char en_1, en_2;        // Limits, cells
extern unsigned char en_m;              // 1 or 255 (-1)
unsigned char enit, en_ct, en_old_y;
unsigned char en_moved, en_next;        // Moved in this step, and en_m for the next one
unsigned int en_spr;

#asm
	._enems
		defs 8 * 3
	._en_t
		defb 0
	._en_v
		defb 0
	._en_mask
		defb 0
	._en_x
		defb 0
	._en_y
		defb 0
	._en_1
		defb 0
	._en_2
		defb 0
	._en_m
		defb 0
#endasm

#ifdef ENABLE_DIAGONAL_ENEMS
	// For each enemy: en_1, en_2 and en_m of its vertical movement, if it has both
	#asm
		._en_diag
			defs 3 * 3
	#endasm
#endif

#ifdef ENABLE_FANTIES
	extern unsigned int fanties [0];    // For each enemy: x, vx, y, vy. 64 = 1 cell
	unsigned int fanty_a, fanty_na;     // Acceleration, and - acceleration
	#asm
		._fanties
			defs 8 * 3
	#endasm
#endif

#ifdef PLAYER_CAN_FIRE
	// Bullets, 8 bytes each: active, x, y, mx, my, address (0 = not drawn), what was there
	extern unsigned char bullets [0];
	#asm
		._bullets
			defs 8 * MAX_BULLETS
	#endasm

	#if ENEMS_LIFE_GAUGE > 1
		unsigned char en_life [MAX_ENEMS];
	#endif
#endif

#ifdef ENABLE_ANIMATED_TILES
	unsigned char ta_n;
	unsigned char ta_p [TILANIM_PERIOD];    // y * 8 + x
#endif

#ifdef ENABLE_PICKUPS
	#define PICKUPS_MAX         16
	unsigned char pk_n, pk_left;            // In this room: how many, and not got yet
	unsigned char pk_p [PICKUPS_MAX];       // y * 8 + x
	unsigned int room_pickups [MAX_SCREENS];    // A bit for each one, 1 = got
#endif

#ifdef ACTIVATE_SCRIPTING
	unsigned char flags [MAX_FLAGS];    // $n in the script
	unsigned char sc_direct;            // Entering a room: tiles are drawn at once
#endif

unsigned int seed;

// Hotspot of the room, and the tile under it
unsigned char hs_t, hs_x, hs_y, hs_under;

// Aux
unsigned char rda, rdb, rdc, rdx, rdy, gpit;
unsigned char cx1, cx2, cy1, cy2;
unsigned char _x, _y, _t;
unsigned int gp_gen;

// For custom.h, which is included before engine.h
void set_map_tile (unsigned char x, unsigned char y, unsigned char t, unsigned char n);
unsigned char attr (unsigned char x, unsigned char y);

// Used before they are defined
void player_frame (void);
void fanty_init (void);
