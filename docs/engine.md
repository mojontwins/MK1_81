# MK1_81 engine notes

How the engine works, for those who change it. To make a game, read the [manual](manual.md).

## The display

`zx81.h` is the only file that knows about the machine, with `zx81_wide.h` for [wide rooms](#wide-rooms).

The room buffer is a valid display file: a `$76`, then `ROOM_H * 4` rows of 32 characters, each ending in `$76`. To scroll, the engine points `D_FILE` to `buffer + 33 * cam_y`. Nothing is copied.

Everything is drawn on the visible screen, so it has to be done in the blank margin after a picture. The engine has its own display handler, which adds 1 to `isrc` as soon as each picture ends. `zx81_update ()` waits for `STEP_FRAMES` pictures and then, in this order:

1. Restores what was behind sprites and HUD.
2. Draws the tile changes in the queue.
3. Scrolls.
4. Saves what is behind HUD and sprites, and draws them.

The main loop calls it first and runs the game logic afterwards. Logic may take longer than a margin; drawing may not.

| Measured in `tools/emu` | T-states |
|---|---|
| Free per frame, 50 Hz | 17,390 |
| Free per frame, 60 Hz | 9,530 |
| `zx81_update`, most in a game of the demo | 7,270 |
| `zx81_update`, 4 sprites, HUD and 2 tile changes | 9,482 |
| `zx81_update`, all the options below at once, 3 bullets | 10,543 |
| Logic, average step of `games/tower` | 7,200. It was 9,700 in 1.1, in C |

With `STEP_FRAMES` 3, all of it fits at 50 Hz, with every option on. At 60 Hz the first two drawing cases fit. With three fanties, bullets, boxes, pick-ups and animated tiles together, some steps draw for too long there, which can flicker, and about one step in five takes 4 frames instead of 3.

Entering a room takes about 9 frames at 50 Hz.

### Wide rooms

With `ROOM_W` 15 or 16 in `config.h`, rooms are wider than the screen, and the camera also moves sideways. `zx81_wide.h` takes the place of part of `zx81.h`. Without `ROOM_W`, none of it is in the game.

The display can't skip the end of a row, so there is no room buffer. There are two pictures of 32 x 24. In each step, all that the camera sees is drawn in the hidden one from `map_buff`, and then `D_FILE` changes to it. They take 1,592 bytes, whatever the size of the room, and tiles, sprites and counters are never seen half drawn.

| Measured in `tools/emu`, with 3 enemies | T-states |
|---|---|
| Map, 32 x 24 | 29,300 |
| Sprites | 4,600 |
| Everything, at 50 Hz | 17 steps per second, as in normal rooms |
| Everything, at 60 Hz | 13 steps per second |

- `ROOM_W * ROOM_H` is 255 at most.
- `games/cheril` is an example.
- `cam_x` is the camera, and `CAM_LEFT` and `CAM_RIGHT` are as `CAM_TOP` and `CAM_BOTTOM`, 12 and 16 if they are not defined.
- `zx81_print` writes in the cells of the screen, not of the room.
- The next step draws everything again. `PRINT TILE`, in the scripts, changes `map_buff`.

### Rules

- Do not write to the room buffer from game code. Use `set_map_tile (x, y, tile, behaviour)`: it updates `map_buff` and `map_attr`, and queues the drawing.
- In `#asm`, write a value of `config.h` as `0 + VALUE`. If it has parentheses, the assembler would take it as an address.
- Do not use `IX`, `IY`, `AF'`, `I` or `R`, and do not move data with `PUSH`, `POP` or `SP`. The display needs them.
- Never put a character code with bit 6 set in the room buffer: the ZX81 executes it. The converters reject them.
- `HALT` waits for one scanline, not for a frame. Use `zx81_wait (frames)`.
- Do not change how long `_disp_top` takes. Vsync has to end when it does in the ROM, or the characters are shown one line off.

### Routines for your assembly

The engine is in assembly, except the main loop, the conditions to win and what is yours. These can be called from `#asm`:

| | In | |
|---|---|---|
| `attr_2` | C = x, A = y, in tiles | L = behaviour, 0 out of the room. Keeps DE |
| `put_tile` | E = x, D = y, A = tile | Changes it, with the behaviour of that tile |
| `set_map_tile_do` | E = x, D = y, C = tile, B = behaviour | Changes it |
| `cm_two_points` | `cx1`, `cy1`, `cx2`, `cy2` | A = the behaviours of both, together. Keeps DE |
| `Ashl16_HL` | A = cells | HL = 64ths of a cell |
| `room_flag` | | HL = what has happened in this room |

The player is in `PL_X`, `PL_VX`, `PL_LIFE` and the rest. See `definitions.h`.

## Units

| | |
|---|---|
| Tile | 4 x 4 cells |
| `gpx`, `gpy` | Player, in cells |
| `player.x`, `player.y`, speeds | 64 units = 1 cell |
| Step | `STEP_FRAMES` pictures. 3 is 17 steps per second at 50 Hz |

The player is 4 x 4 cells and collides with a box two cells wide in its centre. Speeds must stay below 256, one tile per step. Enemies hurt when they are two cells away or less, on both axes.

With the default values, the highest jump is 9 cells: two tiles and a bit.

## Assets

### Graphics

`gfx/tiles.txt` and `gfx/sprites.txt` hold character codes in hexadecimal, 4 rows of 8 digits per tile. Tiles can sit side by side. `ts81` also takes PNG files, 32 x 32 pixels per tile, where each 8 x 8 cell must be a ZX81 character. Block graphics always work. Letters and symbols need a ROM: `ts81.py tiles.png tileset.bin rom=zx81.rom`.

Full screens, `gfx/title.txt` and `gfx/ending.txt`, are 24 rows of 32 characters. `scr81` also takes a 256 x 192 PNG.

Up to 32 tiles. Keep those of the map in 0 to 15: it packs better.

| Tile | |
|---|---|
| 0 | Background. An open lock becomes this |
| 10 to 13, 20 to 31 | Animated pairs, if you use them. See below |
| 14 | Pushable box, with `PLAYER_PUSH_BOXES` |
| 15 | Lock |
| 16, 17, 18 | Refill, object, key |

| Spriteset cell | |
|---|---|
| 0, 1, 2 | Player walking right |
| 3 | In the air, right |
| 4, 5, 6 | Walking left |
| 7 | In the air, left |
| 8 and 9, 10 and 11, 12 and 13 | Enemies type 1, 2 and 3 |
| 14 and 15 | Type 4, the platform |
| 16 | Enemy killed |

With fanties, 16 and 17 are the fanty and the killed enemy is 18. With custom enemies, types 5, 6 and 7 are 16 to 21 and the killed enemy is 22.

In top view the player uses two cells per direction: 0 and 1 right, 2 and 3 left, 4 and 5 up, 6 and 7 down.

### Map

`map/mapa.txt` has one character per tile, 0-9 and A-V for 0 to 31. Raw `.map` files from Mappy work too. One lock per room at most.

A room without floor drops the player into the room below. In the bottom row of rooms, the lower edge is solid.

### Enemies and hotspots

`enems/enems.txt`, or an `.ene` file from Ponedor. Change the name in `comp.bat` or `comp.sh`.

If there is a project of Aportador, `map/mapa.apor`, the map, enemies and hotspots are taken from it, and the text files are not used. Its speeds, and those of `.ene` files, are 1, 2 and 4 for 4, 2 and 1 steps per cell. With 0, the enemy stays where it starts.

    room 1
        object 2 5
        enemy 3 1 7 4 7 2

That is an object at tile 2, 5, and an enemy of type 3 which starts at 1, 7, goes to 4, 7 and back, and takes 2 steps per cell. Steps are 1, 2 or 4.

- Three enemies and one hotspot per room.
- Enemies move along one axis. With `ENABLE_DIAGONAL_ENEMS` they can use both, like in MK1: each one goes and comes back on its own at the same speed, so they bounce inside a rectangle. Types 1 to 3 hurt. Type 4 is a platform, and should not go above row 1.
- They ignore the map. With `PLAYER_PUSH_BOXES`, they turn back at obstacles.
- Type 5 is a fanty, with `ENABLE_FANTIES`. It only uses the starting point.
- A room starts again when the player enters, but dead enemies, hotspots and open locks are remembered in `room_flags`.

### Behaviours

| Value | Meaning |
|---|---|
| 0 | Walkable |
| 1 | Kills |
| 2 | Hides the player from fanties |
| 4 | Platform: only stops the player when falling |
| 8 | Obstacle |
| 64 | Pick-up, with `ENABLE_PICKUPS` |

## Options

All of them are in `config.h`, off by default. Each has a room to play in `demos/`.

| Option | What it does |
|---|---|
| `PLAYER_PUSH_BOXES` | Tile 14 moves one tile when pushed, if the next one is free: no obstacle, hotspot or enemy. Boxes do not fall, and are back in place when the room is entered again |
| `PLAYER_MOGGY_STYLE` | Top view, four directions. No gravity or jump. `FAKE_SIDE_VIEW` uses only the left and right cells |
| `PLAYER_CAN_FIRE` | Bullets are one character, `BULLET_CHAR`. One shot per key press. `ENEMS_LIFE_GAUGE` is how many it takes to kill an enemy. In side view, set `BUTTON_JUMP` to `sp_UP`, or the same key jumps and fires |
| `PLAYER_HAS_JETPAC` | Instead of `PLAYER_HAS_JUMP` |
| `JUMP_DOWN_PLATFORM` | Press down to go through a platform |
| `ENABLE_FANTIES` | Type 5 flies to the player through walls, and goes away while he is behind a tile with behaviour 2 |
| `RANDOM_RESPAWN` | Killed enemies come back as fanties after a while |
| `ENABLE_ANIMATED_TILES` | Tiles go in pairs, starting at this one. Put the even one in the map. At most `TILANIM_PERIOD` per room, one is changed each step |
| `ENABLE_PICKUPS` | Tiles with behaviour 64 are got by touching them, up to 16 per room. They are remembered, and may be animated. `PLAYER_NUM_PICKUPS` is how many you need to win, with any other condition you set |
| `PLAYER_WRAP_X` | The left and right sides of a room are connected |

Bullets kill all enemies but platforms.

## Memory

Program and variables grow from 16514. The stack (`STACK_SIZE`) and the room buffer (33 bytes per row) are at the top of the 16K. The build stops if they meet.

## Tests

    export Z88DK=/path
    tests/run.sh zx81.rom

You need a ZX81 ROM, a C compiler and Python 3. Only the tests use Python. It builds every game and then runs:

| | |
|---|---|
| `tests/test_core.py` | Has a separate model of the engine. It searches a way to win `games/coins` without being hit, plays it, and compares both in every step, at 50 and 60 Hz |
| `tests/options.py` | Builds a small game for each option, plays it, checks what happens, and compares every character on screen with what should be there. Leaves the games in `demos/`. Add names, as in `boxes jetpac`, to run only those |
| `tests/wide.py` | Random games, in normal and in wide rooms. Both have to do the same, and the picture has to be what the camera sees |
| `tests/manual.py` | Follows the tutorial of the manual and wins the game |
| `tools/emu/solve` | Finds a way to win `src`, `games/lamp` and `games/tower`, running the real program. See the [manual](manual.md#10-testing) |

To play a build by script and take pictures:

    cd tools/emu
    gcc -O2 -w -o zx81 zx81.c z80.c
    ./zx81 zx81.rom ../../src/game.p 400 -k '120-126:M' -k '170-200:P' -s 390:shot.pgm

| Option | Meaning |
|---|---|
| `-k F1-F2:KEYS` | Hold keys from frame F1 to F2. `!` is NEWLINE, `_` is SPACE |
| `-s F:file.pgm` | Save the picture shown in frame F |
| `-m ADDR` | Count passes through a hexadecimal address. `-v` prints each one |
| `-t ADDR` | Print the word at an address each time the first `-m` is passed |
| `-r KEYS,KEYS,...` | Change keys each time the first `-m` is passed |
| `-from F` | Start measuring at frame F |
| `-ntsc` | 60 Hz |
| `-n N` | Stop when the first `-m` has been passed N times |
| `-d ADDR:LENGTH` | Dump memory at the end |

It emulates SLOW mode with 16K. No tape, FAST display or sound.

## Code style

That of Churrera. With a copy of its repository:

    python3 tools/air_engine.py FILES
    python3 tools/indent_engine.py FILES

Not for `config.h`.
