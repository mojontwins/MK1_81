// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

extern unsigned char tileset [0];       // 32 tiles, 16 codes each
extern unsigned char spriteset [0];     // 4x4 cells, 16 codes each
extern unsigned char rooms [0];         // Packed by rooms81.py: map, enemies, hotspots
extern unsigned char scr_title [0];     // Full screens, packed by scr81.py
extern unsigned char scr_ending [0];

#asm
	._tileset
		BINARY "tileset.bin"
	._spriteset
		BINARY "spriteset.bin"
	._rooms
		BINARY "rooms.bin"
	._scr_title
		BINARY "title.bin"
	._scr_ending
		BINARY "ending.bin"
#endasm
