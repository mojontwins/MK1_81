# MTE MK1_81

16K bliss in BW. An engine to make games for the ZX81 with 16K, in the style of [MTE MK1](https://github.com/mojontwins/MK1v32).

Rooms are one screen wide and taller than the screen. They scroll vertically inside, and the player flicks from one to the next. Tiles and sprites are 4x4 characters.

**Status: small complete games.** Work in progress, nothing here is final.

| Feature | Status |
|---|---|
| Rooms of 8 x 6 to 8 x 16 tiles, flick on the four sides | Done |
| Vertical scroll, camera, fixed game speed | Done |
| Side view player: acceleration, variable jump, obstacles, platforms, evil tiles, lives | Done |
| Enemies on rails, moving platforms, jumping on enemies | Done |
| Objects, keys, locks, refills, winning | Done |
| Packed rooms (25 bytes on average) and full screens | Done |
| Hooks: `custom.h`, `custom_flick.h` | Done |
| Pushable boxes, top view, firing, jetpac, fanties, animated tiles, pick-ups | Done, off by default |
| Sample game and manual | Next |
| MSC4 scripting, rooms wider than the screen, game builder | After version 1 |

## Try it

`src/game.p` is a small demo with six rooms: get the five coins. There is a key, and a lock. It starts by itself when loaded, on a ZX81 or TS1000 with 16K.

| Keys | |
|---|---|
| O, P or 5, 8 | Left, right |
| M, Q, SPACE, NEWLINE, 7 or 0 | Jump. Hold for a higher jump |

`demos/` has one small room for each option of the engine. They use the same keys, plus Q and A for up and down. With `firing`, `fanties` and `top_view`, M fires; jump is Q in the first two.

## Make your game

1. Copy `src/`.
2. Edit `dev/config.h`: map size, starting point, physics, tile behaviours.
3. Replace the graphics and screens in `gfx/`, `map/mapa.txt` and `enems/enems.txt`.
4. Run `comp.bat` (Windows) or `comp.sh` (Linux). It prints how much memory is left and writes `game.p`.

See [docs/engine.md](docs/engine.md) for formats, limits and how the engine works, and [docs/ult81.md](docs/ult81.md) for the compression.

### What you need

- Python 3, for the converters.
- z88dk 1.10, the one MK1v32 uses.
  - Windows: `env/z88dk10-orig.zip` from MK1v32, unpacked in `C:\z88dk10-orig`.
  - Linux: `tools/linux/make_z88dk.sh` builds it. Then `Z88DK=/path src/comp.sh`.

`comp.bat` has not been tested yet: this was developed on Linux.

## Folders

| Folder | Contents |
|---|---|
| `src/dev` | `config.h`, `custom.h`, `custom_flick.h` and `screens.h` are yours. The rest is the engine |
| `src/gfx`, `src/map`, `src/enems` | Assets of the demo. Graphics are from *Nanako in Classic Japanese Monster Castle 81* and *Uwol 81* |
| `src/utils` | Converters |
| `tools/emu` | Headless ZX81 emulator and regression test. You need a ZX81 ROM |
| `tools/linux` | z88dk 1.10 for Linux |
| `tests` | A test for each option. It also builds the games in `demos` |
| `demos` | One `.p` per option, to try them |
| `docs` | Documentation |

## Licence

[GNU Lesser General Public License v3](LICENSE.LESSER), which adds permissions to the [GNU General Public License v3](LICENSE).

Copyleft 2026 by The Mojon Twins.
