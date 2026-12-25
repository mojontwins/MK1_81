// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// Config.h
// Unused features are not compiled.

// ============================================================================
// I. General configuration
// ============================================================================

#define MAP_W                   3       // Map dimensions in rooms
#define MAP_H                   2
#define ROOM_H                  12      // Room height in tiles, 6 to 16. Width is always 8.

#define SCR_INICIO              3       // Initial room
#define PLAYER_INI_X            1       // Initial tile coordinates
#define PLAYER_INI_Y            9

#define PLAYER_LIFE             5       // Max and starting life gauge
#define PLAYER_REFILL           1       // Life recharge

// The game is won when both conditions are met. Comment out what you don't need.
#define PLAYER_NUM_OBJETOS      5       // Objects to get
//#define SCR_FIN               0       // Be in this room...
//#define PLAYER_FIN_X          6       // ...at this tile
//#define PLAYER_FIN_Y          3

// ============================================================================
// II. Engine type
// ============================================================================

#define STEP_FRAMES             3       // TV frames per game step. 50 / 3 = 17 steps per second

#define BUTTON_JUMP             (sp_FIRE | sp_UP)

//#define DEACTIVATE_KEYS               // If defined, no keys nor locks (tile 15)
//#define DEACTIVATE_OBJECTS            // If defined, no objects
//#define DEACTIVATE_EVIL_TILE          // If defined, no killing tiles (behaviour 1) are detected
#define PLAYER_FLICKERS         24      // Steps the player is invincible after being hit

#define PLAYER_KILLS_ENEMIES            // Jump on enemies to kill them
//#define PLAYER_MIN_KILLABLE   2       // Only those of this type or higher
//#define RESPAWN_ON_ENTER              // Enemies come back when you enter the room again

//#define ENABLE_CUSTOM_ENEMS           // Enemy types 5 to 7. Edit custom.h
//#define ENABLE_CUSTOM_FLICK           // Edit custom_flick.h
//#define ENABLE_CUSTOM_CODE            // Edit custom.h
//#define PLAYER_MOVE_OVERRIDE          // Edit custom.h
//#define PLAYER_CUSTOM_FRAME           // Edit custom.h

// ============================================================================
// III. Screen configuration
// ============================================================================

// The camera keeps the top of the player between these two rows of the screen
#define CAM_TOP                 8
#define CAM_BOTTOM              12
#define CAM_SPEED               2       // Rows per step, at most

// Position of the counters (life, objects, keys), in cells, relative to the visible screen
#define HUD_X                   1
#define HUD_Y                   1

// ============================================================================
// IV. Player movement configuration. 64 units = 1 cell. Per step.
// ============================================================================

#define PLAYER_MAX_VY_CAYENDO   96      // Max falling speed
#define PLAYER_G                12      // Gravity acceleration

#define PLAYER_VY_INICIAL_SALTO 48      // Initial jump velocity
#define PLAYER_MAX_VY_SALTANDO  72      // Max jump velocity
#define PLAYER_INCR_SALTO       24      // Acceleration while JUMP is pressed
#define PLAYER_JUMP_STEPS       7       // For this many steps

#define PLAYER_MAX_VX           64      // Max horizontal velocity
#define PLAYER_AX               24      // Horizontal acceleration
#define PLAYER_RX               24      // Horizontal friction

// ============================================================================
// V. Tile behaviours
// ============================================================================

// 0 = Walkable (no action)
// 1 = Walkable and kills.
// 4 = Platform (only stops player if falling on it)
// 8 = Full obstacle (blocks player from all directions)
//
// Tile 15 is the lock, and should be 8. Tiles 16 to 18 are the refill, the object and
// the key, and should be 0.

unsigned char comportamiento_tiles [] = {
	0, 8, 8, 8, 8, 4, 1, 0, 8, 0, 0, 0, 0, 0, 8, 8,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
