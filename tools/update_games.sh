#!/bin/sh
# MTE MK1_81 - Copies the engine in src/ to a game, or to all those in games/
#
#   tools/update_games.sh [GAME_FOLDER...]
#
# config.h, custom.h, custom_flick.h, screens.h, gfx, map and enems are yours, and stay.

cd "$(dirname "$0")/.."
[ $# -gt 0 ] || set -- games/*
for g in "$@"; do
	cp src/comp.sh src/comp.bat "$g/"
	for f in assets.h churromain.c definitions.h engine.h mainloop.h scripting.h ult81.h zx81.h zx81_wide.h; do
		cp src/dev/$f "$g/dev/"
	done
	mkdir -p "$g/dev/system"
	cp src/dev/system/mk81* "$g/dev/system/"
	echo "$g"
done
