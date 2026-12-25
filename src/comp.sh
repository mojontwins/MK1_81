#!/bin/sh
# MTE MK1_81 - ZX81 16K build (Linux). comp.bat does the same.
# Needs python3 and z88dk 1.10 for Linux: tools/linux/make_z88dk.sh
#
#   Z88DK=/path/to/z88dk ./comp.sh

set -e
game=game
cd "$(dirname "$0")/dev"
: "${Z88DK:?Set Z88DK to the folder made by tools/linux/make_z88dk.sh}"
PATH="$Z88DK/bin:$PATH"; export PATH
PY=${PYTHON:-python3}

value () { sed -n "s/^#define[[:space:]]*$1[[:space:]]*\([0-9]*\).*/\1/p" config.h; }
MAP_W=$(value MAP_W); MAP_H=$(value MAP_H); ROOM_H=$(value ROOM_H)

echo "Converting assets"
$PY ../utils/ts81.py ../gfx/tiles.txt tileset.bin
$PY ../utils/ts81.py ../gfx/sprites.txt spriteset.bin
$PY ../utils/rooms81.py ../map/mapa.txt ../enems/enems.txt rooms.bin rooms.h $MAP_W,$MAP_H $ROOM_H
$PY ../utils/scr81.py ../gfx/title.txt title.bin
$PY ../utils/scr81.py ../gfx/ending.txt ending.bin

echo "Compiling"
mkdir -p system/linux
tr -d '\r' < system/mk81.cfg | sed -e "s#c:.z88dk10-orig#$Z88DK#g" -e '/^#/!s#\\#/#g' -e 's/^COPYCMD.*/COPYCMD cp/' > system/linux/mk81.cfg
ZCCCFG=system/linux/ Z80_OZFILES="$Z88DK/lib/" zcc +mk81 -vn -unsigned -m -o $game.bin churromain.c
$PY ../utils/p81.py $game.bin ../$game.p $ROOM_H
rm -f zcc_opt.def
