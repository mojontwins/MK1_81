# Churrera '81

The companion application of MK1_81.

Run `churrera81.exe` on Windows, or `./churrera81` on Linux. Nothing else is needed, but keep it in the folder of MK1_81, next to `src` and `env`.

- **New game** makes a copy of `src` with the name you give it, wherever you want.
- **Open a game** asks for the folder of one you have.
- Or choose one of the sample games.

Next time it opens the same one.

The theme, light or dark, the language, English or Spanish, and the font of the code are in **File > Settings**.

## The project

On the left is everything the game has. Click on something to open it.

| | |
|---|---|
| Graphics | Tiles, sprites, and what each tile does |
| Map and enemies | A look at the map, and Aportador to change it |
| Configuration | `dev/config.h`, in pages |
| Screens | Title and ending |
| Script | `script/script.spt`, with the rooms and the tiles at hand |
| Code | The files in `dev`. Yours are at the top, and the rest are in Engine |
| Build and memory | The game, and where the 16K go |

**CTRL + S** saves everything that has changed. If you change a file with another program, it is read again when you come back.

### Configuration

Each line of `config.h` is here with its comment. The ones with a box can be turned on and off. Everything else in the file stays as it was, so you can still edit it by hand.

### Tile behaviours

Choose a behaviour and click on the tiles. The right button takes the one a tile has. **Other** is any number, for your own code.

### Map and enemies

**Edit the map** (F2) and **Enemies and objects** (F3) open [Aportador](https://github.com/mojontwins/churrera), with your tiles. What you save there appears here.

The map is then in `map/mapa.apor`. New games have it from the start. The first time you edit the map of a game with text files, they become `mapa.txt.old` and `enems.txt.old`.

- Hotspots are 1 object, 2 key and 3 refill. One per room.
- Enemies have three things you need: their type (1 to 3 enemies, 4 platform, 5 fanty), where they go, along one axis (or both, with `ENABLE_DIAGONAL_ENEMS`: the map shows the whole way), and the speed `n`: 0 static, 1 slow, 2 normal, 4 fast. New ones have 0, so they do not move until you give them a speed. Three per room at most.
- Rooms are 8 tiles wide, or 15 or 16 with `ROOM_W`, in the configuration. The size of the map can be changed in the configuration or in Aportador, and the other follows. If the width changes, the rooms have other numbers: `SCR_INICIO` and `SCR_FIN` are changed for you, but not the ones in a script.
- The tiles in Aportador are the ones you had when you opened it. Close it and open it again to see new ones.

### Screens

The title and the ending are 32 x 24 characters. They are drawn like the tiles, with **Characters** and **Paint** (see [Two ways to draw](#two-ways-to-draw)), and there is more:

- **Text** (X). Click where it starts, and type. ENTER goes to the next line, under the first letter, and ESC ends. The box on the right chooses black or white letters. The ZX81 only has capitals.
- **Select**. Drag, and then the buttons below only change that. CTRL + C copies it, and CTRL + V pastes it with the mouse, also in the other screen. The right button ends.
- **Fill**. All that is the same and together changes to the character chosen.

They are packed, and what repeats takes less: an empty screen is almost free, and one full of drawings is not. See it in Build and memory.

### Script

What can be written is in [Scripting](scripting.md). Turn on `ACTIVATE_SCRIPTING` in the configuration to use it.

- As you type, it offers what can go there, with what it does. **CTRL + SPACE** does it at any time, and **TAB** goes to the next thing to fill in. What MSC4 does not take is red.
- On the right is the room that the line is about, with the tiles it names in orange. Click on a tile and its `x, y` goes into the script. Click on one of the tiles above and its number does.
- Inside a block of `DECOS`, choose a tile and paint on the room. The right button removes.
- **Outline** has the sections. **Flags** has the flags with their names, how many times they are set and read, and which ones look wrong.
- **Check** (CTRL + F7) compiles the script without building the game. Click on an error to go to its line.

| | |
|---|---|
| CTRL + PAGE UP, PAGE DOWN | Clause before, after. With SHIFT, section |

### Code

It is the editor of Churrera. Two files can be seen side by side: click on a side, then on a file.

- What the configuration leaves out is grey.
- **F12**, or CTRL + click, goes to where something is defined. **ALT + LEFT** comes back.
- **CTRL + F** finds, **CTRL + H** replaces, and **CTRL + SHIFT + F** finds in all the files.
- **Reindent** and **Auto-indent** use our style.
- **Changes** shows what is different from the engine in `src`.
- **?** has the rest of the keys.

`config.h`, `rooms.h` and `msc.h` can be read, but not changed: the configuration or the build make them.

### Build and run

| | |
|---|---|
| F5 | Build. It saves everything first |
| F6 | Build and run |
| F7 | Run what was built |
| F8 | Can it be won? |

The first time, it asks for what it needs:

- **z88dk 1.10**. On Windows, it can install the one in `env` in `C:\z88dk10-orig`. On Linux, make it with `tools/linux/make_z88dk.sh`.
- **The emulator**, EightyOne for example. It is started with the `.p` file, so set it to a ZX81 with 16K.

Both can be changed in **File > Settings**.

If something is wrong, click on the error to go to it, in the code, the script or the map. What it runs is the `comp.bat` or `comp.sh` of the game, so you can build without the application too.

### Can it be won?

It plays the last thing you built on its own, pressing keys, and looks for a way to win without losing a life. It takes from seconds to some minutes, and you see where it is. If nothing has been built, it builds it first. The emulator is not needed.

If it finds a way, there is one: it is the real program that has won. If it does not, it tells you the rooms it could reach, which usually shows where the way is closed. But it only takes one path, so it may also stop at a dead end that a player could avoid.

### A new version of the engine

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

"In the game" shows a tile repeated, or a sprite moving over tile 0. The names under each cell depend on the configuration: with fanties or top view, for example, they change.

## PNG

**File > Export to PNG** and **Import from PNG** let you use another program, for tiles, sprites, and the two screens. Each square of 8 x 8 pixels has to be a character of the ZX81. If one is not, nothing is imported, and it tells you which.

Without a window:

    churrera81 FOLDER --export-png tiles|sprites|title|ending FILE.png
    churrera81 FOLDER --import-png tiles|sprites|title|ending FILE.png

## Building it

`app/build.sh linux windows`. It is written in C++ with [FLTK](https://www.fltk.org) 1.4, which is downloaded and becomes part of the program. The characters are in `app/res/font.png`.
