#!/bin/sh
# MTE MK1_81 - Builds src/utils/msc4 and msc4.exe from the msc4 submodule
#
#   git submodule update --init
#   tools/update_msc4.sh [linux] [win32]
#
# Needs FreeBASIC 1.10.1 (fbc) in the PATH. For win32 from Linux, also its win32 runtime
# and mingw-w64. MSC4 is changed in its own repository, never here.

set -e
cd "$(dirname "$0")/../msc4"
[ -f msc4.bas ] || { echo "Run: git submodule update --init"; exit 1; }
SRC="msc4.bas mtparser.bas cmdlineparser.bas mt5bitEsc.bas"
OUT=../src/utils
[ $# -gt 0 ] || set -- linux win32
for t in "$@"; do
	case $t in
		linux) fbc -static -x $OUT/msc4 $SRC; strip $OUT/msc4;;
		win32) fbc -target i686-w64-mingw32 -x $OUT/msc4.exe $SRC; i686-w64-mingw32-strip $OUT/msc4.exe;;
	esac
done
ls -l $OUT/msc4*
