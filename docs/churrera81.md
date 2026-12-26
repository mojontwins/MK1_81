# Churrera '81

The companion application of MK1_81. For now it has the editor of tiles and sprites.

Run `churrera81.exe` on Windows, or `./churrera81` on Linux. Nothing else is needed, but keep it in the folder of MK1_81, next to `src`.

Tiles and sprites belong to a game, so first:

- **New game** makes one, a copy of `src` with the name you give it, wherever you want.
- **Open a game** asks for the folder of one you have.
- Or choose one of the sample games.

Next time it opens the same one.

It edits `gfx/tiles.txt` and `gfx/sprites.txt`. Your comments and the layout of the files stay as they are.

## Two ways to draw

**Characters** (C). Choose one of the 128 in the palette, and put it with the left button. The right button takes the one under the mouse.

**Paint** (P). Each character is 2 x 2 dots, so a tile is 8 x 8, and the characters are worked out for you. Paint with black (B), white (W) or grey (G). The right button paints with the other colour, and CTRL + click takes the one there.

Black and white dots can go anywhere. Grey only exists in half characters, two dots side by side, and the other half has to be of one colour. So, in a character with grey:

- You always paint two dots at a time.
- If the other half had one black and one white dot, it takes the colour there was more of in the character. If there were two of each, black.

Before you click, the square under the mouse shows what you will get.

## Keys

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
