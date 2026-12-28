#!/bin/sh
# MTE MK1_81 - Every test. For those who change the engine: a game needs none of this.
#
#   Z88DK=/path tests/run.sh zx81.rom [fast]
#
# Needs a C compiler and Python 3. fast leaves out the winning of the big game.

set -e
rom=$(realpath "$1")
cd "$(dirname "$0")/.."
T=tools/emu
cc -O2 -w -o $T/zx81 $T/zx81.c $T/z80.c
cc -O3 -w -o $T/solve $T/solve.c $T/z80.c

echo "The games have the engine in src/"
for g in games/*; do
	for f in comp.sh comp.bat dev/assets.h dev/churromain.c dev/definitions.h dev/engine.h dev/mainloop.h dev/scripting.h dev/ult81.h dev/zx81.h dev/zx81_wide.h dev/system/mk81.cfg dev/system/mk81_crt0.asm; do
		cmp src/$f $g/$f || { echo "Run tools/update_games.sh"; exit 1; }
	done
done

for g in src games/*; do
	echo "Building $g"
	$g/comp.sh > /tmp/mk81_build.txt 2>&1 || { cat /tmp/mk81_build.txt; exit 1; }
	grep " free" /tmp/mk81_build.txt

	# Every character has to start with its first line. It depends on when vsync ends
	for hz in "" -ntsc; do
		$T/zx81 "$rom" $g/game.p 600 -k 120-126:M -k 200-500:PM -s 90:/tmp/mk81.pgm -s 180:/tmp/mk81.pgm -s 400:/tmp/mk81.pgm $hz > /tmp/mk81_shots.txt
		[ $(grep -c "192 picture lines, the first one is line 0 of its characters" /tmp/mk81_shots.txt) = 3 ] || { cat /tmp/mk81_shots.txt; exit 1; }
	done
done

tests/i18n.py
tests/ene.py
tests/grammar.py
tests/test_core.py "$rom"
tests/options.py "$rom"
tests/wide.py "$rom"
tests/manual.py "$rom"
$T/solve "$rom" src
$T/solve "$rom" games/lamp - O P M OM PM A
if [ "$2" != fast ]; then
	$T/solve "$rom" games/tower - O P M OM PM A
fi
echo "Everything is right"
