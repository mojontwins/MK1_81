# MK1_81 manual

How to make a game for the ZX81 with 16K. You need no programming for a complete game, and a little C if you want something of your own.

1. [What you need](#1-what-you-need)
2. [First build](#2-first-build)
3. [Your first game](#3-your-first-game)
4. [Rooms](#4-rooms)
5. [Enemies, objects, keys and locks](#5-enemies-objects-keys-and-locks)
6. [Graphics](#6-graphics)
7. [Configuration](#7-configuration)
8. [Your own code](#8-your-own-code)
9. [Memory](#9-memory)
10. [Testing](#10-testing)
11. [When something goes wrong](#11-when-something-goes-wrong)

## 1. What you need

- **A text editor.** Every file of a game is text.
- **z88dk 1.10**, the C compiler. Nothing else has to be installed.
  - Windows: unpack `env/z88dk10-orig.zip` in `C:\`, so that `C:\z88dk10-orig\bin` exists. If it is somewhere else, put the folder in the variable `Z88DK`. Churrera '81 can install it for you.
  - Linux: run `tools/linux/make_z88dk.sh FOLDER`, which builds it there. You need `gcc` with 32 bit support.
- **An emulator**, such as EightyOne, set to a ZX81 with 16K.

The converters in `src/utils` come as `.exe` files, with their source. On Linux they are compiled the first time you build.

## 2. First build

Copy the folder `src` and give it the name of your game. Then, in the copy:

- Windows: run `comp.bat`.
- Linux: `Z88DK=/path/to/z88dk ./comp.sh`

It ends like this:

      9663  free
    Output: ../game.p

Load `game.p` in the emulator. It starts by itself. Move with O and P, or 5 and 8. Jump with M, Q, SPACE, NEWLINE, 7 or 0; hold the key to jump higher. It has two rooms and two coins.

These files are yours to edit. The rest is the engine:

| File | Contents |
|---|---|
| `map/mapa.txt` | The map |
| `enems/enems.txt` | Enemies, objects, keys and refills |
| `gfx/tiles.txt`, `gfx/sprites.txt` | Graphics |
| `gfx/title.txt`, `gfx/ending.txt` | Full screens |
| `script/script.spt` | The script, if you turn it on. See [Scripting](scripting.md) |
| `dev/config.h` | Settings |
| `dev/custom.h`, `dev/custom_flick.h` | Your code |
| `dev/screens.h` | What the title, ending and game over do |

## 3. Your first game

This turns the skeleton into a game with four rooms, a key and a lock. Follow it in your copy of `src`.

**The map.** Rooms are 8 x 12 tiles, one character per tile. `0` is empty, `1` brick, `3` floor, `5` a platform you can jump through, `6` a skull that kills, `7` a window and `F` a lock. Replace `map/mapa.txt` with this:

```map/mapa.txt
; 2 x 2 rooms, 8 x 12 tiles each

11111111 | 11111111
10000001 | 10000001
10000001 | 10700001
10070001 | 10000001
10000001 | 10000001
10055001 | 10550001
10000001 | 10000001
15500551 | 10005501
10000001 | 10000001
10055001 | 10550001
10000000 | F0000001
33333333 | 11155111
-------------------
11111111 | 11100111
10000001 | 10000001
10000001 | 10055001
10070001 | 10000001
10000001 | 10500001
10055001 | 10000001
10000001 | 10055001
15500001 | 10000001
10000001 | 10000551
10055000 | 05000001
10000000 | 00060001
33333333 | 33333333
```

Rooms are numbered from the left and from the top, starting with 0. You start in room 2, the lower left. The way is right to room 3, up through its ceiling to room 1, and through the lock to room 0.

**Who is in each room.** Replace `enems/enems.txt`. Coordinates are tiles, and the upper left one is 0, 0:

```enems/enems.txt
room 0
	object 3 4
	enemy 1 1 6 6 6 2

room 1
	object 2 4

room 2
	object 4 4

room 3
	key 4 5
	enemy 2 6 2 6 7 2
```

`enemy 2 6 2 6 7 2` is an enemy of type 2 which goes from 6, 2 to 6, 7 and back, and takes 2 steps per character.

**The settings.** In `dev/config.h`, change these lines:

```dev/config.h
#define MAP_W                   2
#define MAP_H                   2
#define SCR_INICIO              2
#define PLAYER_INI_X            1
#define PLAYER_INI_Y            10
#define PLAYER_NUM_OBJETOS      3
```

Build again and play. The game ends when you have the three coins.

**One option.** Make the coins harder to reach on the way back: in `dev/config.h`, remove the `//` before `#define JUMP_DOWN_PLATFORM`. Now A drops you through the platform under your feet, so you can also go back down from room 1.

From here, `games/coins` has six rooms with a bit of everything, `games/tower` is a bigger game with boxes, fanties, animated tiles and its own code, and `games/lamp` tells a small story with a script.

## 4. Rooms

- Rooms are 8 tiles wide, unless you define [`ROOM_W`](engine.md#wide-rooms). `ROOM_H` is their height, 6 to 16 tiles, the same for all. The screen shows 6 at a time and scrolls.
- The map is `MAP_W` x `MAP_H` rooms, in one text file. Spaces, `|` and `-` are ignored, and `;` starts a comment.
- The player goes to the next room through any gap in the border. **Both rooms need the gap in the same place**, or he will appear inside a wall.
- A `.map` file from Mappy also works. Change the name in `comp.bat` or `comp.sh`, and add `fixmappy` at the end of that line if Mappy added an empty tile at the start.

### What the player can do

With the default settings:

- He jumps two tiles up, and across a gap of about four tiles.
- He is one tile wide and high, but only the middle half collides at the sides, so he fits in a gap one tile wide.
- To go up to another room, put a platform within two tiles of the ceiling, leave a gap in the ceiling, and use platforms (`5`) as the floor of that gap in the room above. He lands on them as he comes through.
- He falls to the room below through any gap in the floor. In the bottom row of rooms, the lower edge is solid.

### Tiles

A map uses tiles `0` to `9` and `A` to `V`, 0 to 31. **Keep to 0 to 15**: rooms take less memory. What each tile does is up to you: see [Behaviours](#behaviours). A few are special:

| Tile | |
|---|---|
| `0` | Background. An open lock, a box that moves or a pick-up leave this behind |
| `A` to `D` | Animated pairs `A` `B` and `C` `D`, if you turn them on |
| `E` | Box, if you turn it on |
| `F` | Lock. One per room at most |
| 16, 17, 18 | Refill, object and key. The engine puts them, not the map |

## 5. Enemies, objects, keys and locks

`enems/enems.txt` says what is in each room, after a line `room N`. Order does not matter, and rooms without anything can be left out.

    enemy TYPE X1 Y1 X2 Y2 STEPS
    object X Y
    key X Y
    refill X Y

- **Enemies**: three per room at most. They start at X1, Y1, go to X2, Y2 and come back, along one axis (or both, with `ENABLE_DIAGONAL_ENEMS`: see below). `STEPS` is the steps they take per character: 1 is fast, and the default, 2 normal, 4 slow.
  - Types 1, 2 and 3 hurt. The only difference is how they look.
  - Type 4 is a moving platform. Do not put it above row 1.
  - With `ENABLE_DIAGONAL_ENEMS`, X and Y can both change. Each axis goes and comes back on its own, at the same speed. In a square, that is a diagonal; in any other rectangle, the enemy bounces inside it.
  - Type 5 is a fanty, which flies to the player. Needs `ENABLE_FANTIES`. Only X1, Y1 count.
- **Object, key or refill**: one per room. It stands in the tile you say, so there should be floor under it.
- **Locks**: put `F` in the map, closing a gap. The player opens it by touching it with a key.

Dead enemies, open locks and what you took are remembered. Everything else starts again when you come back to a room, and boxes too.

A file from Ponedor (`.ene`) also works. Change the name in `comp.bat` or `comp.sh`.

### With Aportador

If the game has `map/mapa.apor`, a project of Aportador, the map, enemies and objects are taken from there, and `mapa.txt` and `enems.txt` are not used. [Churrera '81](churrera81.md) makes it and opens it for you.

- Object, key and refill are hotspots of type 1, 2 and 3.
- The speed of an enemy, `n`, is 0 static, 1 slow, 2 normal or 4 fast. A new enemy has 0, so give it a speed or it will not move. Fanties have their own speed.

## 6. Graphics

The ZX81 has no graphics of its own to define: everything is made with its 64 characters and their inverse. A tile and a sprite are both 4 x 4 characters, and each character is written with two hexadecimal digits. A tile is four rows of eight digits, and they may sit side by side:

    96969696 89898984
    8E808080 1B000085
    96969696 89848989
    80808E80 00851B00

That is two tiles, background and brick. Leave an empty line between strips of tiles.

| Code | Character |
|---|---|
| `00` | Space, white |
| `01` to `07` | Quarters in black. Add 1 for the upper left, 2 for the upper right and 4 for the lower left |
| `08` | Grey |
| `09`, `0A` | Lower half grey, upper half grey |
| `0B` to `1B` | `"` `£` `$` `:` `?` `(` `)` `>` `<` `=` `+` `-` `*` `/` `;` `,` `.` |
| `1C` to `25` | 0 to 9 |
| `26` to `3F` | A to Z |
| `80` to `BF` | The same, inverse: swap black and white. `80` is black |

Any other code would crash the ZX81, so the converters reject it.

The easiest way to draw them is with [Churrera '81](churrera81.md), which edits these files.

You can also use a PNG, in black and white. Change the name in `comp.bat` or `comp.sh`:

- Tiles and sprites: 32 x 32 pixels each, side by side, with any number of columns and rows.
- Screens: 256 x 192.
- Each 8 x 8 cell has to be a character of the ZX81. If one is not, the converter tells you which. To use letters too, add `rom=` and the path of a ZX81 ROM at the end of the line.

### Sprites

| Cell of `sprites.txt` | |
|---|---|
| 0, 1, 2 | Player walking right |
| 3 | In the air, right |
| 4, 5, 6 | Walking left |
| 7 | In the air, left |
| 8 and 9, 10 and 11, 12 and 13 | Enemies type 1, 2 and 3 |
| 14 and 15 | Type 4, the platform |
| 16 | Enemy killed |

They have no mask: they cover what is behind.

- With `ENABLE_FANTIES`, 16 and 17 are the fanty, and the killed enemy is 18.
- With `ENABLE_CUSTOM_ENEMS`, types 5, 6 and 7 are 16 to 21, and the killed enemy is 22.
- With `PLAYER_MOGGY_STYLE`, the player is 0 and 1 to the right, 2 and 3 to the left, 4 and 5 up, 6 and 7 down.

## 7. Configuration

Everything is in `dev/config.h`. `#define NAME` turns something on, and `//` before it turns it off. What is off takes no memory.

**I. General.** Size of the map, where you start, lives, and how to win:

- `PLAYER_NUM_OBJETOS`: get this many objects.
- `SCR_FIN`: be in this room. With `PLAYER_FIN_X` and `PLAYER_FIN_Y`, at this tile too.
- `PLAYER_NUM_PICKUPS`: get this many pick-ups.

All the ones you define have to be true at the same time.

**II. Engine type.** What the game can do. `demos/` has a game to try for each.

| Setting | What it does |
|---|---|
| `STEP_FRAMES` | Speed of the game: TV pictures per step. 3 gives 17 steps per second. Do not go below 3 |
| `BUTTON_JUMP`, `BUTTON_FIRE` | `sp_FIRE` is M, SPACE, NEWLINE and 0. `sp_UP` is Q and 7 |
| `PLAYER_PUSH_BOXES` | Tile `E` can be pushed, one tile at a time. Boxes do not fall |
| `PLAYER_WRAP_X` | The left and right sides of a room are connected |
| `ENABLE_PICKUPS` | Tiles with behaviour 64 are taken by touching them. 16 per room at most |
| `ENABLE_ANIMATED_TILES 10` | `A` and `B` alternate, and `C` and `D`. In the map, put `A` or `C` |
| `PLAYER_HAS_JUMP` | Jump |
| `PLAYER_HAS_JETPAC` | Fly instead of jumping |
| `JUMP_DOWN_PLATFORM` | Down drops you through a platform |
| `PLAYER_KILLS_ENEMIES` | Jump on enemies to kill them |
| `PLAYER_MIN_KILLABLE` | But only those of this type or higher |
| `PLAYER_MOGGY_STYLE` | Seen from above: four directions, no gravity |
| `FAKE_SIDE_VIEW` | With the one before, the player only looks left and right |
| `PLAYER_CAN_FIRE` | Shoot. In side view, set `BUTTON_JUMP` to `sp_UP`, or one key does both |
| `MAX_BULLETS`, `ENEMS_LIFE_GAUGE` | Bullets at a time, and how many it takes to kill an enemy |
| `ENABLE_DIAGONAL_ENEMS` | Enemies and platforms can move on both axes, bouncing in a rectangle |
| `RESPAWN_ON_ENTER` | Enemies come back when you enter the room again |
| `ENABLE_FANTIES` | Type 5 follows the player, through walls |
| `RANDOM_RESPAWN` | Killed enemies come back as fanties. Needs the one before |
| `DEACTIVATE_KEYS`, `DEACTIVATE_OBJECTS`, `DEACTIVATE_EVIL_TILE` | Leave out what you don't use, to save memory |

**III. Screen.** When the camera moves, and where the counters are: L for life, O for objects, K for keys, C for pick-ups.

**IV. Movement.** Speeds, in 64ths of a character per step. Keep them all below 256. For a higher jump, raise `PLAYER_JUMP_STEPS` first.

### Behaviours

**V.** `comportamiento_tiles` has one number per tile, in order:

| Number | The tile |
|---|---|
| 0 | Does nothing |
| 1 | Kills |
| 2 | Hides the player from fanties |
| 4 | Is a platform: only stops you when you fall on it |
| 8 | Is solid |
| 64 | Is a pick-up, with `ENABLE_PICKUPS` |
| 128 | Runs the section `SPECIAL TILE TOUCHED` of the script |

Tiles 14 and 15, the box and the lock, should be 8.

## 8. Your own code

For most things you don't need C: a [script](scripting.md) can handle characters who talk, doors, levers, items and endings. `games/lamp` is made with one. For the rest, there is C.

`dev/custom.h` has empty functions which the engine calls. Turn them on in `config.h`:

| Setting | Functions |
|---|---|
| `ENABLE_CUSTOM_CODE` | `entering_game`, `entering_screen`, `before_vsync` in every step, `player_was_hit` |
| `ENABLE_CUSTOM_ENEMS` | `extra_enems_move`, for types 5 to 7. 6 and 7 with fanties |
| `PLAYER_MOVE_OVERRIDE` | `player_move_override`. Return 1 to move the player yourself |
| `PLAYER_CUSTOM_FRAME` | `player_custom_frame`. Return the cell of the player |
| `ENABLE_CUSTOM_FLICK` | In `custom_flick.h`. Return 0 to keep the player in the room |

This opens a gate in `games/tower` when you have all the coins:

```c
void entering_screen (void) {
	if (n_pant == SCR_FIN && player.objs == PLAYER_NUM_OBJETOS) {
		set_map_tile (3, 8, 0, 0);
	}
}
```

What you will need most:

| | |
|---|---|
| `n_pant` | Room |
| `gpx`, `gpy` | Player, in characters. A tile is 4 |
| `player.life`, `player.objs`, `player.keys` | Set `hud_dirty = 1` after changing them |
| `pad0`, `pad_this_frame` | Keys held, and just pressed. A bit is **0** when its key is down: test `(pad0 & sp_LEFT) == 0` |
| `maincounter` | Goes up by 1 in each step |
| `attr (x, y)` | Behaviour of a tile of the room |
| `set_map_tile (x, y, tile, behaviour)` | Change a tile. The only right way to draw in the room |
| `zx81_print (x, y, "TEXT")` | Text in a full screen, from `screens.h`. Not in a room |
| `playing = 0;` | End the game. With `success = 1;`, won |

Read [the rules](engine.md#rules) before writing assembly.

## 9. Memory

The end of each build is the memory report:

        125  system variables
       6188  program, assets and variables, ends at $58A8
       1585  room buffer / display file, at $790F
        192  stack
       8294  free

If it does not fit, the build stops and says by how much. What things take:

| | Bytes |
|---|---|
| Engine, with the default settings | About 4,000 |
| A room, with its enemies | 25 on average, if it is 12 tiles high |
| A tile or a sprite cell | 16 |
| A full screen | 150 to 400 |
| Room buffer | 132 per row of tiles in `ROOM_H`, and 1 |
| Top view | 310 less than side view |
| Firing | 300 |
| Boxes | 210 |
| Pick-ups | 240 |
| Fanties | 270, and 60 more if they respawn |
| Animated tiles | 140 |
| Scripts | 1,000 to 1,500, and the script itself |
| Jumping down, jetpac, wrap | 20 or less |
| Leaving out keys | 80 less |

Those of the options were measured one by one, and change a little with what else is on.

To make room: turn off what you don't use, repeat tiles in rooms (runs of the same tile and rows like the one above pack best), and keep to 16 tiles in the map.

## 10. Testing

To try a room quickly, set `SCR_INICIO`, `PLAYER_INI_X` and `PLAYER_INI_Y` to it.

In [Churrera '81](churrera81.md#can-it-be-won), **Can it be won?** looks for a way to finish your game.

`tools/emu` has two programs for Linux, and that is one of them. They need a ZX81 ROM, which is not included. With `solve`, `-` instead of the ROM also works.

    cd tools/emu
    gcc -O3 -w -o solve solve.c z80.c
    ./solve zx81.rom ../../games/tower - O P M OM PM A

`solve` looks for a way to finish your game without losing a life, playing the real program. The keys after the folder are the ones it may press; `-` is none. If it says `NOT SOLVED`, it lists the rooms it could reach, which usually shows where the way is closed. It takes from seconds to a few minutes, and more for big games. It only takes one path, so it may also stop at a dead end that a player could avoid.

The other one, `zx81`, plays a script and takes pictures. See [engine.md](engine.md#tests).

## 11. When something goes wrong

| | |
|---|---|
| `expected N tiles` | `MAP_W`, `MAP_H` and `ROOM_H` do not match the map, or a row is short |
| `out of the room` | Coordinates in `enems.txt` are tiles inside the room, 0 to 7 across |
| `two hotspots in room` | One object, key or refill per room |
| `would be executed, not drawn` | A character code from `40` to `7F` or from `C0` |
| `DOES NOT FIT` | See [Memory](#9-memory) |
| The build stops at `Compiling` | Look at the line of `config.h` or `custom.h` in the message |
| The player gets stuck when changing rooms | The gaps do not match on both sides |
| The game cannot be won | Fewer objects in the map than `PLAYER_NUM_OBJETOS`. The build tells you how many there are |

To move a game to a newer engine, `tools/update_games.sh YOUR_GAME` copies it over, and leaves your files alone. On Windows, copy the engine files from `src/dev` by hand. Then compare your `config.h` with the new one, in case it has new settings.
