# ULT81: how rooms and screens are packed

Rooms, with their enemies and hotspots, and full screens are packed with a variation of [ULT](https://github.com/mojontwins/Churrera/tree/main/third_party/ultpack), tuned for rooms of 8 tiles and little memory. One unpacker, `src/dev/ult81.h`, does everything: 132 bytes, variables included.

## Results

Bytes per room of 8x12 tiles, index and tables included:

| Format | Nanako 81 | Uwol 81 | 33 maps |
|---|---|---|---|
| RLE62 | 35.5 | 41.5 | 44.5 |
| RLE53 | 26.1 | 33.4 | 37.0 |
| RLE44 | 24.6 | 31.0 | 35.1 |
| ULT, 6 bits per tile (default) | 26.2 | 24.8 | 28.7 |
| ULT, 5 bits per tile | 25.5 | 24.5 | 28.1 |
| **ULT81** | **22.6** | **22.0** | **25.0** |

The 33 maps are both games and 31 from MK1v32, with 852 rooms in all. The MK1v32 maps were cut again into 8x12 rooms, so they are only an approximation of real ZX81 maps. All have 32 different tiles at most.

Full screens of Nanako 81 (two) and Uwol 81, in bytes:

| Format | | | |
|---|---|---|---|
| ZX0, optimal | 322 | 408 | 285 |
| ULT81 | 319 | 409 | 274 |

They are even, so ZX0 is not used: its decoder would take 68 bytes more.

The unpacker was run on the 852 rooms, 500 random ones and the screens of the demo, and all came out right. A room takes 24,700 T-states on average and 38,400 at most.

### What changed from ULT

- No table of frequent tiles. With 16 tiles, 4 bits per tile say it all.
- As many bits per tile as the map needs. **Keep the map in tiles 0 to 15** and each tile takes 4 bits instead of 5. That includes 14, the box, and 15, the lock. Hotspots, 16 to 18, are not in the map.
- One byte per room, its length, instead of a 16 bit offset.
- Two copies of the same kind never go together, so after a copy the other one takes one bit less.
- There is a row of tile 0 above the room to copy from.

### What did not help

A table of 2, 4 or 8 tiles, a palette per room, other codes for lengths, other copy distances, and going by columns. Arithmetic coding would save about 2.6 bytes more per room, but its unpacker would be bigger by about as much as a whole map saves.

## Format

Bits are read from the highest.

| Bits | Meaning |
|---|---|
| `1` tile | A tile |
| `0 0` gamma | Repeat the last tile n times |
| `0 1` gamma | Copy n tiles from the row above |
| After a repeat: `0` gamma | Copy from the row above |
| After a copy: `0` gamma | Repeat the last tile |

`gamma` is an interlaced Elias gamma code: for each bit of n below the first, a `0` and the bit. Then a `1`. The tile before the first one is 0. n is 255 at most.

### Rooms

`rooms.bin` is one byte per room with its length, and then the rooms. After the tiles, in the same stream:

| Bits | Contents |
|---|---|
| 2 | Hotspot: 0 none, 1 object, 2 key, 3 refill |
| 3 + 4 | Its x and y, if there is one |
| 2 | Number of enemies |
| 3, 1, 2, 3, 4, 4 | For each: type, 1 if vertical, speed (moves when step AND speed = 0), x, y, and the x or y where it turns |

So an enemy takes 17 bits and an empty slot nothing. With `ENABLE_DIAGONAL_ENEMS`, the second field has 2 bits, where 2 means both axes. Then the end has 8 bits, x and y. So an enemy takes 18 bits, or 22 if it uses both axes.

### Full screens

The same, with rows of 32 characters and 7 bits for each: inverse, and the code from 0 to 63. There is no row above the first one.
