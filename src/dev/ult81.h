// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// ult81.h
// Unpacker for rooms and full screens. Format in docs/ult81.md

// Rows of the room buffer end in $76. Writing skips them.
// Based on ULT (Churrera, third_party/ultpack).

#asm
		// HL = packed data, DE = destination
		// (ult_up) = - width, (ult_mark) = 1 << (8 - bits per cell), (ult_end) = end of destination
		// Returns HL and C ready to read more bits. B = last cell written

	.ult81_unpack
		ld   (ult_sp), sp
		ld   bc, 0x0080                     // Last cell = 0, no bits read yet

	.ult_next
		call ult_bit
		jr   c, ult_lit
		call ult_bit
		jr   c, ult_above

	.ult_left                               // Repeat the last cell
		call ult_gamma
	.ult_left_loop
		push af
		ld   a, b
		call ult_put
		pop  af
		dec  a
		jr   nz, ult_left_loop
		call ult_bit                        // Next cannot be the same: 1 bit is enough
		jr   c, ult_lit

	.ult_above                              // Copy from the row above
		call ult_gamma
	.ult_above_loop
		push af
		push hl
		ld   hl, (ult_up)
		add  hl, de
		ld   a, (hl)
		pop  hl
		call ult_put
		pop  af
		dec  a
		jr   nz, ult_above_loop
		call ult_bit
		jr   nc, ult_left

	.ult_lit
		ld   a, (ult_mark)
		call ult_bits
		bit  6, a                           // Only full screens: inverse is bit 6
		jr   z, ult_lit_1
		xor  0xC0
	.ult_lit_1
		call ult_put
		jr   ult_next

		// Write A. When finished, return from ult81_unpack
	.ult_put
		ld   (de), a
		ld   b, a
		inc  de
		ld   a, (de)
		cp   0x76
		jr   nz, ult_put_1
		inc  de
	.ult_put_1
		ld   a, (ult_end)
		cp   e
		ret  nz
		ld   a, (ult_end + 1)
		cp   d
		ret  nz
		ld   sp, (ult_sp)
		ret

		// Interlaced Elias gamma -> A
	.ult_gamma
		ld   a, 1
	.ult_gamma_1
		call ult_bit
		ret  c
		call ult_bit
		rla
		jr   ult_gamma_1

		// n bits -> A. A = 1 << (8 - n) at entry
	.ult_bits
		call ult_bit
		rla
		jr   nc, ult_bits
		ret

		// Next bit -> carry. C holds the bits not read yet, with a 1 below them
	.ult_bit
		sla  c
		ret  nz
		ld   c, (hl)
		inc  hl
		rl   c                              // Carry was 1, the mark
		ret

	.ult_sp
		defw 0
	.ult_up
		defw 0
	.ult_end
		defw 0
	.ult_mark
		defb 0
#endasm
