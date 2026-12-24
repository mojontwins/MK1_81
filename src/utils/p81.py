#!/usr/bin/env python3
# MTE MK1_81
# Copyleft 2026 by The Mojon Twins
"""Program (org 16514) to an autostarting .P file, checking that it fits in 16K.

  p81.py game.bin game.p ROOM_H [STACK_SIZE]
"""
import sys

if len(sys.argv) < 4: sys.exit(__doc__)
code = open(sys.argv[1], "rb").read()
stack = int(sys.argv[4]) if len(sys.argv) > 4 else 192
buf_size = 33 * int(sys.argv[3]) * 4 + 1
buf = 0x8000 - stack - buf_size
end = 16514 + len(code)

print("  %5d  system variables" % 125)
print("  %5d  program, assets and variables, ends at $%04X" % (len(code) + 5, end - 1))
print("  %5d  room buffer / display file, at $%04X" % (buf_size, buf))
print("  %5d  stack" % stack)
if end > buf: sys.exit("p81: DOES NOT FIT, %d bytes too many" % (end - buf))
print("  %5d  free" % (buf - end))

w = lambda v: bytes([v & 255, v >> 8])


def line(n, body):
	body += b"\x76"
	return bytes([n >> 8, n & 255]) + w(len(body)) + body


# 1 REM <code>
# 2 RAND USR 16514
prog = line(1, b"\xEA" + code) + line(2, bytes([0xF9, 0xD4, 0x1D, 0x22, 0x21, 0x1D, 0x20, 0x7E, 0x8F, 1, 4, 0, 0]))
d_file = 0x407D + len(prog)
screen = b"\x76" * 25                   # Collapsed: it only has to survive until the program starts
v = d_file + len(screen)
s = bytearray(0x407D - 0x4009)


def put(a, b):
	s[a - 0x4009:a - 0x4009 + len(b)] = b


put(0x400A, w(1))                       # E_PPC
put(0x400C, w(d_file))
put(0x400E, w(d_file + 1))              # DF_CC
put(0x4010, w(v))                       # VARS
put(0x4014, w(v + 1))                   # E_LINE
put(0x4016, w(v + 5))                   # CH_ADD
put(0x401A, w(v + 6))                   # STKBOT
put(0x401C, w(v + 6))                   # STKEND
put(0x401F, w(0x405D))                  # MEM
put(0x4022, b"\x02")                    # DF_SZ
put(0x4025, b"\xFF\xFF\xFF\x37")        # LAST_K, debounce, MARGIN
put(0x4029, w(0x407D))                  # NXTLIN: autostart
put(0x4034, b"\xFF\xFF")                # FRAMES
put(0x4039, b"\x21\x18\x40")            # S_POSN, CDFLAG
open(sys.argv[2], "wb").write(bytes(s) + prog + screen + b"\x80")
print("Output: " + sys.argv[2])
