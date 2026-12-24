# MTE MK1_81

16K bliss in BW. An engine to make games for the ZX81 with 16K, in the style of [MTE MK1](https://github.com/mojontwins/MK1v32).

Rooms are one screen wide and taller than the screen. They scroll vertically inside, and the player flicks from one to the next. Tiles and sprites are 4x4 characters.

**Status: core engine.** Work in progress, nothing here is final.

| Feature | Status |
|---|---|
| Rooms of 8 x 6 to 8 x 16 tiles, RLE53 maps, flick on the four sides | Done |
| Vertical scroll, camera, fixed game speed, up to 4 sprites | Done |
| Side view player: acceleration, variable jump, obstacles, platforms, evil tiles, lives | Done |
| Hooks: `custom.h`, `custom_flick.h` | Some |
| Enemies, hotspots, keys and locks, winning the game, ZX0 screens | Next |
| Pushable boxes, top view, firing, jetpac, fanties, animated tiles, pick-ups | Later |
| MSC4 scripting, rooms wider than the screen, game builder | After version 1 |

## Try it

`src/game.p` is a small demo with four rooms. It starts by itself when loaded, on a ZX81 or TS1000 with 16K.

| Keys | |
|---|---|
| O, P or 5, 8 | Left, right |
| M, Q, SPACE, NEWLINE, 7 or 0 | Jump. Hold for a higher jump |

## Make your game

1. Copy `src/`.
2. Edit `dev/config.h`: map size, starting point, physics, tile behaviours.
3. Replace `gfx/tiles.txt`, `gfx/sprites.txt` and `map/mapa.txt`.
4. Run `comp.bat` (Windows) or `comp.sh` (Linux). It prints how much memory is left and writes `game.p`.

See [docs/engine.md](docs/engine.md) for formats, limits and how the engine works.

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
| `src/gfx`, `src/map` | Assets of the demo. Graphics are from *Nanako in Classic Japanese Monster Castle 81* |
| `src/utils` | Converters |
| `tools/emu` | Headless ZX81 emulator and regression test. You need a ZX81 ROM |
| `tools/linux` | z88dk 1.10 for Linux |
| `docs` | Documentation |
