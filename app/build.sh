#!/bin/sh
# Builds Churrera '81, and leaves it at the top of the repository. Also env/bin/*/solve
#
#   app/build.sh [linux] [windows] [-- OPTIONS FOR CMAKE]
#
# Linux needs cmake, g++ and the X11 development files (libx11-dev,
# libxext-dev, libxft-dev, libxinerama-dev, libxcursor-dev, libxrender-dev,
# libxfixes-dev, libfontconfig1-dev). Windows, from Linux, g++-mingw-w64-x86-64.
# FLTK 1.4.4 is downloaded: with -DFLTK_SOURCE=FOLDER, it uses that one.

set -e
A="$(cd "$(dirname "$0")" && pwd)"
what=
while [ $# -gt 0 ] && [ "$1" != "--" ]; do what="$what $1"; shift; done
[ $# -gt 0 ] && shift
for t in ${what:-linux}; do
	B="$A/build/$t"
	case $t in
		linux)
			cmake -S "$A" -B "$B" "$@"
			cmake --build "$B" -j"$(nproc)" --target churrera81 gfx_test project_test
			"$B/gfx_test" "$A"/../src/gfx/tiles.txt "$A"/../src/gfx/sprites.txt
			T="$(mktemp -d)"
			"$B/project_test" "$A/.." "$T"
			rm -rf "$T"
			strip -o "$A/../churrera81" "$B/churrera81"
			# The one that sees if a game can be won
			gcc -O3 -w -s -static -o "$A/../env/bin/linux/solve" "$A/../tools/emu/solve.c" "$A/../tools/emu/z80.c";;
		windows)
			cmake -S "$A" -B "$B" -DCMAKE_TOOLCHAIN_FILE="$A/mingw.cmake" "$@"
			cmake --build "$B" -j"$(nproc)" --target churrera81
			x86_64-w64-mingw32-strip -o "$A/../churrera81.exe" "$B/churrera81.exe"
			x86_64-w64-mingw32-gcc -O3 -w -s -static -o "$A/../env/bin/windows/solve.exe" "$A/../tools/emu/solve.c" "$A/../tools/emu/z80.c";;
		*) echo "linux or windows"; exit 1;;
	esac
done
