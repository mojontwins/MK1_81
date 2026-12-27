# Churrera '81

The companion application of MK1_81.

Run `churrera81.exe` on Windows, or `./churrera81` on Linux. Nothing else is needed, but keep it in the folder of MK1_81, next to `src` and `env`.

- **New game** makes a copy of `src` with the name you give it, wherever you want.
- **Open a game** asks for the folder of one you have.
- Or choose one of the sample games.

Next time it opens the same one.

## The project

On the left is everything the game has. Click on something to open it.

| | |
|---|---|
| Graphics | Tiles, sprites, and what each tile does |
| Map and enemies | A look at the map, and Aportador to change it |
| Settings | `dev/config.h`, in pages |
| Screens, Script, Code | The files, as text |
| Build and memory | The game, and where the 16K go |

**CTRL + S** saves everything that has changed. If you change a file with another program, it is read again when you come back.

### Settings

Each line of `config.h` is here with its comment. The ones with a box can be turned on and off. Everything else in the file stays as it was, so you can still edit it by hand.

### Tile behaviours

Choose a behaviour and click on the tiles. The right button takes the one a tile has. **Other** is any number, for your own code.

### Map and enemies

**Edit the map** (F2) and **Enemies and objects** (F3) open [Aportador](https://github.com/mojontwins/churrera), with your tiles. What you save there appears here.

The map is then in `map/mapa.apor`. New games have it from the start. The first time you edit the map of a game with text files, they become `mapa.txt.old` and `enems.txt.old`.

- Hotspots are 1 object, 2 key and 3 refill. One per room.
- Enemies have three things you need: their type (1 to 3 enemies, 4 platform, 5 fanty), where they go, along one axis, and the speed `n`: 0 static, 1 slow, 2 normal, 4 fast. New ones have 0, so they do not move until you give them a speed. Three per room at most.
- Rooms are always 8 tiles wide. The size of the map can be changed in the settings or in Aportador, and the other follows. If the width changes, the rooms have other numbers: `SCR_INICIO` and `SCR_FIN` are changed for you, but not the ones in a script.
- The tiles in Aportador are the ones you had when you opened it. Close it and open it again to see new ones.

### Build and run

| | |
|---|---|
| F5 | Build. It saves everything first |
| F6 | Build and run |
| F7 | Run what was built |

The first time, it asks for what it needs:

- **z88dk 1.10**. On Windows, it can install the one in `env` in `C:\z88dk10-orig`. On Linux, make it with `tools/linux/make_z88dk.sh`.
- **The emulator**, EightyOne for example. It is started with the `.p` file, so set it to a ZX81 with 16K.

Both can be changed in **Game > Programs**. What it runs is the `comp.bat` or `comp.sh` of the game, so you can build without the application too.

Each game has its own copy of the engine. When you get a new version of MK1_81, open your game and choose **Game > Update the engine**. Your files stay as they are.

## Tiles and sprites

It edits `gfx/tiles.txt` and `gfx/sprites.txt`. Your comments and the layout of the files stay as they are.

## Two ways to draw

**Characters** (C). Choose one of the 128 in the palette, and put it with the left button. The right button takes the one under the mouse.

**Paint** (P). Each character is 2 x 2 dots, so a tile is 8 x 8, and the characters are worked out for you. Paint with black (B), white (W) or grey (G). The right button paints with the other colour, and CTRL + click takes the one there.

Black and white dots can go anywhere. Grey only exists in half characters, two dots side by side, and the other half has to be of one colour. So, in a character with grey:

- You always paint two dots at a time.
- If the other half had one black and one white dot, it takes the colour there was more of in the character. If there were two of each, black.

Before you click, the square under the mouse shows what you will get.

## Keys for tiles and sprites

| | |
|---|---|
| T, S | Tiles, sprites |
| H, V | Flip left and right, up and down |
| I, DEL | Invert, clear |
| CTRL + cursors | Move one character. What goes out comes back on the other side |
| CTRL + C, V | Copy, paste. Also from tiles to sprites |
| CTRL + Z, Y | Undo, redo |
| CTRL + S | Save |

Letters and most signs have no mirror image. When you flip, they move to their place, and stay as they are.

**+** adds a tile or cell at the end, and **-** removes the last one. The first ones, which the engine uses, cannot be removed.

"In the game" shows a tile repeated, or a sprite moving over tile 0. The names under each cell depend on the settings in `config.h`: with fanties or top view, for example, they change.

## PNG

**File > Export to PNG** and **Import from PNG** let you use another program. Each square of 8 x 8 pixels has to be a character of the ZX81. If one is not, nothing is imported, and it tells you which.

Without a window:

    churrera81 FOLDER --export-png tiles|sprites FILE.png
    churrera81 FOLDER --import-png tiles|sprites FILE.png

## Building it

`app/build.sh linux windows`. It is written in C++ with [FLTK](https://www.fltk.org) 1.4, which is downloaded and becomes part of the program. The characters are in `app/res/font.png`.
