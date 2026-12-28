# MTE MK1_81

16K bliss in BW. An engine to make games for the ZX81 with 16K, in the style of [MTE MK1](https://github.com/mojontwins/MK1v32).

Rooms are one screen wide and taller than the screen. They scroll vertically inside, and the player flicks from one to the next. Tiles and sprites are 4x4 characters.

## Try it

| Game | |
|---|---|
| `games/tower/game.p` | *Coin Tower*. 18 rooms, 10 coins, and a way out at the top. Pushable boxes, moving platforms, fanties |
| `games/cheril/game.p` | *Cheril of the Bosque*, from MK1 v3.2, being ported. 25 rooms of 15 x 10 tiles, wider than the screen. Its graphics are provisional |
| `games/lamp/game.p` | *The Lamp*. Six rooms, made with a script: a wizard, a lever, a portal. Press A to talk and use things |
| `games/coins/game.p` | Six rooms and five coins |
| `demos/*.p` | One room for each option of the engine |

They start by themselves when loaded, on a ZX81 or TS1000 with 16K.

| Keys | |
|---|---|
| O, P or 5, 8 | Left, right |
| M, SPACE, NEWLINE or 0 | Jump, or fire in `firing`, `fanties` and `top_view`. Hold for a higher jump |
| Q or 7, A or 6 | Up, down. Q also jumps |

## Churrera '81

The companion application, `churrera81.exe`. It has the tree of the project, editors for the tiles, sprites and screens, the script and the code, the configuration, and the map with Aportador. It builds the game, runs it, shows where the 16K go, and finds out if it can be won. In English and Spanish. See [its manual](docs/churrera81.md).

## Make your game

1. Unpack `env/z88dk10-orig.zip` in `C:\`. Nothing else has to be installed. On Linux, run `tools/linux/make_z88dk.sh FOLDER` instead.
2. Copy `src/`, which is a very small game.
3. Run `comp.bat`, or `comp.sh` on Linux, and load `game.p` in an emulator.
4. Follow the [manual](docs/manual.md). It starts with a complete game, step by step.

## What it does

- Rooms of 8 x 6 to 8 x 16 tiles with vertical scroll, flicking on the four sides.
- Side view, with jump or jetpac, or top view.
- Enemies on rails, moving platforms, fanties, jumping on enemies, firing.
- Objects, keys and locks, refills, pick-ups, pushable boxes, animated tiles.
- Rooms packed in 25 bytes on average, enemies included.
- Scripts, with [MSC4](https://github.com/mojontwins/msc4), as in MK1: talk, use, open, win.
- Your own code, with the hooks of MK1.

For later: rooms wider than the screen.

## Folders

| Folder | Contents |
|---|---|
| `src` | The skeleton: engine, converters and a two-room game. Copy it to start |
| `games` | Sample games. They use the converters in `src/utils` |
| `demos` | One `.p` per option |
| `app` | Source of Churrera '81 |
| `docs` | [Manual](docs/manual.md), [scripting](docs/scripting.md), [engine notes](docs/engine.md) and [compression](docs/ult81.md) |
| `env` | z88dk 1.10 for Windows, and Aportador |
| `msc4` | The script compiler, a submodule. Not needed to make games: it is already built in `src/utils` |
| `tools` | Headless ZX81 emulator, a program which finds out if a game can be won, and z88dk for Linux |
| `tests` | Only for those who change the engine |

Graphics are from *Nanako in Classic Japanese Monster Castle 81* and *Uwol 81*. z88dk has its own licence.

## Licence

[GNU Lesser General Public License v3](LICENSE.LESSER), which adds permissions to the [GNU General Public License v3](LICENSE).

Copyleft 2026 by The Mojon Twins.
