// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// Config.h
// Unused features are not compiled.

// ============================================================================
// I. General configuration
// ============================================================================

#define MAP_W                   2       // Map dimensions in rooms
#define MAP_H                   1
#define ROOM_H                  12      // Room height in tiles, 6 to 16
//#define ROOM_W                15      // Rooms wider than the screen, 15 or 16. If not defined, 8

#define SCR_INICIO              0       // Initial room
#define PLAYER_INI_X            1       // Initial tile coordinates
#define PLAYER_INI_Y            10

#define PLAYER_LIFE             5       // Max and starting life gauge
#define PLAYER_REFILL           1       // Life recharge

// The game is won when both conditions are met. Comment out what you don't need.
#define PLAYER_NUM_OBJETOS      2       // Objects to get
//#define SCR_FIN               0       // Be in this room...
//#define PLAYER_FIN_X          6       // ...at this tile
//#define PLAYER_FIN_Y          3
//#define PLAYER_NUM_PICKUPS    20      // Pick-ups to get, with ENABLE_PICKUPS

// ============================================================================
// II. Engine type
// ============================================================================

#define STEP_FRAMES             3       // TV frames per game step. 50 / 3 = 17 steps per second

// Buttons for jump (or jetpac) and fire. With PLAYER_CAN_FIRE, leave jump in sp_UP
#define BUTTON_JUMP             (sp_FIRE | sp_UP)
#define BUTTON_FIRE             sp_FIRE

// General
// -------

//#define PLAYER_PUSH_BOXES             // Tile 14 is pushable. It should be 8

//#define DEACTIVATE_KEYS               // If defined, no keys nor locks (tile 15)
//#define DEACTIVATE_OBJECTS            // If defined, no objects
//#define DEACTIVATE_EVIL_TILE          // If defined, no killing tiles (behaviour 1) are detected
#define PLAYER_FLICKERS         24      // Steps the player is invincible after being hit

//#define PLAYER_WRAP_X                 // Leave by the left, enter by the right. No flick to the sides

//#define ENABLE_PICKUPS                // Tiles with behaviour 64 are got by touching them
//#define ENABLE_ANIMATED_TILES 10      // Pairs of tiles from this one (even) to 13, and from 19 (20), alternate
#define TILANIM_PERIOD          16      // Steps. Power of two. Also, how many tiles per room are animated

// Side view
// ---------

#define PLAYER_HAS_JUMP
//#define PLAYER_HAS_JETPAC             // Instead of PLAYER_HAS_JUMP
//#define JUMP_DOWN_PLATFORM            // Press down to go through platforms (behaviour 4)

#define PLAYER_KILLS_ENEMIES            // Jump on enemies to kill them
//#define PLAYER_MIN_KILLABLE   2       // Only those of this type or higher

// Top view
// --------

//#define PLAYER_MOGGY_STYLE            // Top view. Side view settings are ignored
//#define FAKE_SIDE_VIEW                // The player only faces left and right

// Shooting
// --------

//#define PLAYER_CAN_FIRE               // In top view, it fires in four directions
#define MAX_BULLETS             2
#define PLAYER_BULLET_SPEED     2       // Cells per step, 1 to 3
#define PLAYER_BULLET_Y_OFFSET  1       // Cells from the top of the player, side view
#define BULLET_CHAR             0x97    // Inverse asterisk
#define ENEMS_LIFE_GAUGE        1       // Shots to kill an enemy

// Enemies
// -------

//#define ENABLE_DIAGONAL_ENEMS         // Enemies which start and end in different rows and columns bounce in that rectangle
//#define RESPAWN_ON_ENTER              // Enemies come back when you enter the room again
//#define ENABLE_FANTIES                // Enemies of type 5 fly to the player
//#define RANDOM_RESPAWN                // Killed enemies come back as fanties. Needs ENABLE_FANTIES
#define FANTY_MAX_V             40      // Flying speed, 64 = 1 cell per step
#define FANTY_A                 3       // Acceleration

// Scripting
// ---------

//#define ACTIVATE_SCRIPTING            // The game has a script, in script/script.spt. See docs/scripting.md
#define MAX_FLAGS               32      // Variables of the script, a byte each
#define BUTTON_SCRIPT           sp_DOWN // Runs the PRESS FIRE sections
#define TEXT_BOX_Y              2       // Row of the screen where text boxes start

// Custom
// ------

//#define ENABLE_CUSTOM_ENEMS           // Enemy types 5 to 7 (6 and 7 with fanties). Edit custom.h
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

#define PLAYER_INCR_JETPAC      24      // Jetpac thrust. More than PLAYER_G
#define PLAYER_MAX_VY_JETPAC    56      // Max speed going up with the jetpac

// Horizontal in side view, both axes in top view
#define PLAYER_MAX_VX           64      // Max horizontal velocity
#define PLAYER_AX               24      // Horizontal acceleration
#define PLAYER_RX               24      // Horizontal friction

// ============================================================================
// V. Tile behaviours
// ============================================================================

// 0 = Walkable (no action)
// 1 = Walkable and kills.
// 2 = Walkable and hides: fanties go away from the player
// 4 = Platform (only stops player if falling on it)
// 8 = Full obstacle (blocks player from all directions)
// 64 = Pick-up, with ENABLE_PICKUPS
//
// Tile 14 is the box and 15 the lock. Both should be 8. Tiles 16 to 18 are the refill, the object and
// the key, and should be 0.

unsigned char comportamiento_tiles [] = {
	0, 8, 8, 8, 8, 4, 1, 0, 8, 0, 0, 0, 0, 0, 8, 8,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
