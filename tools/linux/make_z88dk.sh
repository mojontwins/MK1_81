#!/bin/sh
# MTE MK1_81
# Builds z88dk 1.10, the version MK1 uses, for Linux x86-64.
#
#   ./make_z88dk.sh Z88DK10_ORIG_ZIP OUT_DIR
#
#   Z88DK10_ORIG_ZIP  env/z88dk10-orig.zip from https://github.com/mojontwins/MK1v32
#   OUT_DIR           where to put it. Then: Z88DK=OUT_DIR src/comp.sh
#
# The tools are built from z88dk's own history, as of the 1.10 release. Headers and
# libraries come from the zip, so the result matches the Windows build.
# Needs git, unzip, make and 32 bit gcc (Debian / Ubuntu: apt install gcc-multilib).

set -e
[ -f "$1" ] && [ -n "$2" ] || { sed -n '2,14p' "$0"; exit 1; }
ZIP=$(realpath "$1"); mkdir -p "$2"; OUT=$(cd "$2" && pwd)
COMMIT=49ee3c92f2680e20b6e785e8a7284f1a13cad7c4
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
CC32="gcc -m32 -w -fcommon -fwrapv -fno-strict-aliasing -O1 -DUNIX"

git init -q "$TMP/z88dk"
cd "$TMP/z88dk"
git fetch -q --depth 1 https://github.com/z88dk/z88dk $COMMIT
git checkout -q FETCH_HEAD
unzip -q "$ZIP" 'z88dk10-orig/lib/*' 'z88dk10-orig/include/*' -d "$TMP"
mkdir -p "$OUT/bin"
cp -r "$TMP/z88dk10-orig/lib" "$TMP/z88dk10-orig/include" "$OUT/"

cd src
printf '#define PREFIX "%s/"\n#define EXEC_PREFIX ""\n' "$OUT" > config.h
(cd sccz80  && $CC32 -std=gnu89 -o "$OUT/bin/sccz80"  *.c)
(cd cpp     && $CC32 -std=gnu89 -o "$OUT/bin/zcpp"    *.c)
(cd copt    && $CC32 -std=gnu89 -o "$OUT/bin/copt"    copt.c)
(cd zcc     && $CC32 -std=gnu89 -o "$OUT/bin/zcc"     zcc.c)
(cd appmake && $CC32 -std=gnu89 -o "$OUT/bin/appmake" *.c)
# "typedef int bool" is not C any more
sed -i 's/^typedef int bool;/#include <stdbool.h>/' z80asm/types.h
make -s -C z80asm CC="$CC32 -std=gnu99" z80asm > /dev/null
cp z80asm/z80asm "$OUT/bin/"
echo "Done: Z88DK=$OUT"
