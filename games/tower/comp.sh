#!/bin/sh
# MTE MK1_81 - ZX81 16K build (Linux). comp.bat does the same.
# Needs a C compiler, and z88dk 1.10 for Linux: tools/linux/make_z88dk.sh
#
#   Z88DK=/path/to/z88dk ./comp.sh

set -e
game=game
cd "$(dirname "$0")/dev"
: "${Z88DK:?Set Z88DK to the folder made by tools/linux/make_z88dk.sh}"
PATH="$Z88DK/bin:$PATH"; export PATH

# The converters. The games in games/ use those in src/
U=../utils
[ -d $U ] || U=../../../src/utils
mkdir -p $U/linux
for t in ts81 scr81 rooms81 p81; do
	if [ ! -x $U/linux/$t ] || [ $U/$t.c -nt $U/linux/$t ] || [ $U/common.h -nt $U/linux/$t ]; then
		${CC:-cc} -O2 -w -o $U/linux/$t $U/$t.c
	fi
done

echo "Converting assets"
$U/linux/ts81 ../gfx/tiles.txt tileset.bin
$U/linux/ts81 ../gfx/sprites.txt spriteset.bin
# The map of Aportador, if there is one, or the .txt files
MAP="../map/mapa.txt ../enems/enems.txt"
[ -f ../map/mapa.apor ] && MAP="../map/mapa.apor -"
$U/linux/rooms81 $MAP rooms.bin rooms.h config.h
$U/linux/scr81 ../gfx/title.txt title.bin
$U/linux/scr81 ../gfx/ending.txt ending.bin
if [ -f ../script/script.spt ]; then
	${MSC4:-$U/msc4} in=../script/script.spt v=3 target=zx81 interpreter=msc.h text=text.bin > msc4.txt || { cat msc4.txt; exit 1; }
	grep "Wrote" msc4.txt
fi

echo "Compiling"
mkdir -p system/linux
tr -d '\r' < system/mk81.cfg | sed -e "s#c:.z88dk10-orig#$Z88DK#g" -e '/^#/!s#\\#/#g' -e 's/^COPYCMD.*/COPYCMD cp/' > system/linux/mk81.cfg
ZCCCFG=system/linux/ Z80_OZFILES="$Z88DK/lib/" zcc +mk81 -vn -unsigned -m -o $game.bin churromain.c
$U/linux/p81 $game.bin ../$game.p config.h
rm -f zcc_opt.def
