#!/bin/sh
# MTE MK1_81 - The converters for Windows, from Linux. Needs mingw-w64
cd "$(dirname "$0")"
for t in ts81 scr81 rooms81 p81; do
	i686-w64-mingw32-gcc -Os -s -w -static -o $t.exe $t.c || exit 1
done
