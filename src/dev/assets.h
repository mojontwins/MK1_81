// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

extern unsigned char tileset [0];       // 32 tiles, 16 codes each
extern unsigned char spriteset [0];     // 4x4 cells, 16 codes each
extern unsigned char mapa [0];          // Index, then rooms in RLE53

#asm
	._tileset
		BINARY "tileset.bin"
	._spriteset
		BINARY "spriteset.bin"
	._mapa
		BINARY "map.bin"
#endasm
