# MK1_81 engine notes

## The display

`zx81.h` is the only file that knows about the machine.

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
| Logic, player and 3 enemies | about 18,000 |

With `STEP_FRAMES` 3, all of it fits at 50 and 60 Hz. At 60 Hz drawing has no room left: more work per step will flicker there.

Entering a room takes about 9 frames at 50 Hz.

### Rules

- Do not write to the room buffer from game code. Use `set_map_tile (x, y, tile, behaviour)`: it updates `map_buff` and `map_attr`, and queues the drawing.
- Do not use `IX`, `IY`, `AF'`, `I` or `R`, and do not move data with `PUSH`, `POP` or `SP`. The display needs them.
- Never put a character code with bit 6 set in the room buffer: the ZX81 executes it. The converters reject them.
- `HALT` waits for one scanline, not for a frame. Use `zx81_wait (frames)`.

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

`gfx/tiles.txt` and `gfx/sprites.txt` hold character codes in hexadecimal, 4 rows of 8 digits per tile. Tiles can sit side by side. `ts81.py` also takes PNG files, 32 x 32 pixels per tile, where each 8 x 8 cell must be a ZX81 character. Block graphics always work. Letters and symbols need a ROM: `ts81.py tiles.png tileset.bin rom=zx81.rom`.

Full screens, `gfx/title.txt` and `gfx/ending.txt`, are 24 rows of 32 characters. `scr81.py` also takes a 256 x 192 PNG.

Up to 32 tiles. Keep those of the map in 0 to 15: it packs better.

| Tile | |
|---|---|
| 0 | Background. An open lock becomes this |
| 14 | Reserved for the pushable box |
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

### Map

`map/mapa.txt` has one character per tile, 0-9 and A-V for 0 to 31. Raw `.map` files from Mappy work too. One lock per room at most.

A room without floor drops the player into the room below. In the bottom row of rooms, the lower edge is solid.

### Enemies and hotspots

`enems/enems.txt`, or an `.ene` file from Ponedor. Change the name in `comp.bat` or `comp.sh`.

    room 1
        object 2 5
        enemy 3 1 7 4 7 2

That is an object at tile 2, 5, and an enemy of type 3 which starts at 1, 7, goes to 4, 7 and back, and takes 2 steps per cell. Steps are 1, 2 or 4.

- Three enemies and one hotspot per room.
- Enemies move along one axis. Types 1 to 3 hurt. Type 4 is a platform, and should not go above row 1.
- They ignore the map.
- A room starts again when the player enters, but dead enemies, hotspots and open locks are remembered in `room_flags`.

### Behaviours

| Value | Meaning |
|---|---|
| 0 | Walkable |
| 1 | Kills |
| 4 | Platform: only stops the player when falling |
| 8 | Obstacle |

## Memory

Program and variables grow from 16514. The stack (`STACK_SIZE`) and the room buffer (33 bytes per row) are at the top of the 16K. The build stops if they meet.

## Tests

    cd tools/emu
    gcc -O2 -w -o zx81 zx81.c z80.c
    ./test_core.py zx81.rom

It has a separate model of the engine, in Python. It searches a way to win the demo without being hit, plays it in the emulator, and compares both in every step. Then the game has to be won.

To play a build by script and take pictures:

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

It emulates SLOW mode with 16K. No tape, FAST display or sound.

## Code style

That of Churrera. With a copy of its repository:

    python3 tools/air_engine.py FILES
    python3 tools/indent_engine.py FILES

Not for `config.h`.
