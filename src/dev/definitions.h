// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// Pad bits. 0 = pressed, as in MK1.
#define sp_UP                   0x01
#define sp_DOWN                 0x02
#define sp_LEFT                 0x04
#define sp_RIGHT                0x08
#define sp_FIRE                 0x80

#define ROOM_W                  8
#define ROOM_TILES              (ROOM_W * ROOM_H)
#define ROOM_ROWS               (ROOM_H * 4)
#define MAX_SCREENS             (MAP_W * MAP_H)

// Top left cell of the player: 0 to MAX_GPX, 0 to MAX_GPY
#define MAX_GPX                 28
#define MAX_GPY                 (ROOM_ROWS - 4)
#define MAX_CAM_Y               (ROOM_ROWS - 24)

// RAM from the top: stack, room buffer. The program must end before ROOM_BUFFER.
#define STACK_SIZE              192
#define ROOM_BUFFER_SIZE        (33 * ROOM_ROWS + 1)
#define ROOM_BUFFER             (32768 - STACK_SIZE - ROOM_BUFFER_SIZE)

// Sprites
#define SPR_MAX                 4
#define SPR_PLAYER              0
#define SPR_HIDDEN              255

typedef struct {
	unsigned char x, y;                 // Cells, within the room
	unsigned char f;                    // Cell in the spriteset or SPR_HIDDEN
	unsigned int adr;                   // Where it was drawn. 0 = nowhere
	unsigned char bg [16];              // What was there
} SPRITE;

SPRITE sprites [SPR_MAX];

#define UPD_MAX                 8       // Tile changes per step
#define HUD_W                   3

// Player states
#define EST_NORMAL              0
#define EST_PARP                2

typedef struct {
	signed int x, y;                    // 64 units = 1 cell
	signed int vx, vy;
	unsigned char saltando, cont_salto;
	unsigned char facing;               // 0 = right, 4 = left
	unsigned char possee;
	unsigned char estado, ct_estado;
	unsigned char life;
} INERCIA;

INERCIA player;

unsigned char gpx, gpy;                 // Player position in cells
unsigned char pad0;
unsigned char n_pant, on_pant, x_pant, y_pant;
unsigned char cam_y;
unsigned char playing;
unsigned char maincounter;

unsigned char map_buff [ROOM_TILES];
unsigned char map_attr [ROOM_TILES];

// Aux
unsigned char rda, rdb, rdx, rdy, gpit;
unsigned char cx1, cx2, cy1, cy2;
unsigned char _x, _y, _t;

// For custom.h, which is included before engine.h
void set_map_tile (unsigned char x, unsigned char y, unsigned char t, unsigned char n);
unsigned char attr (unsigned char x, unsigned char y);
