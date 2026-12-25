; MTE MK1_81
; Copyleft 2026 by The Mojon Twins

; Startup code. Replaces z88dk's zx81_crt0: no BASIC, no stdio, own stack.
; The program is a REM line, started with RAND USR 16514.

	MODULE  mk81_crt0

	INCLUDE "zcc_opt.def"

	XREF    _main

	XDEF    l_dcal
	XDEF    cleanup

	org     16514

	call    0x02E7               ; FAST: NMI off, so RAM can be rebuilt safely
	ld      sp, 0x8000
	jp      _main

.cleanup
	jr      cleanup

.l_dcal
	jp      (hl)
