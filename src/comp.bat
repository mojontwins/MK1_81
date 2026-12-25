@echo off
rem MTE MK1_81 - ZX81 16K build (Windows). comp.sh does the same on Linux.
rem Needs python 3 in the PATH, and z88dk 1.10 in C:\z88dk10-orig
rem (env\z88dk10-orig.zip in https://github.com/mojontwins/MK1v32)

setlocal
set game=game
cd /d "%~dp0dev"
set PATH=C:\z88dk10-orig\bin;%PATH%
set Z80_OZFILES=C:\z88dk10-orig\lib\
rem This config is ours. The stock zx81.cfg needs a library which is not in the zip
set ZCCCFG=system\

for /f "tokens=3" %%a in ('findstr /r /c:"^#define MAP_W " config.h') do set MAP_W=%%a
for /f "tokens=3" %%a in ('findstr /r /c:"^#define MAP_H " config.h') do set MAP_H=%%a
for /f "tokens=3" %%a in ('findstr /r /c:"^#define ROOM_H " config.h') do set ROOM_H=%%a

echo Converting assets
python ..\utils\ts81.py ..\gfx\tiles.txt tileset.bin || goto error
python ..\utils\ts81.py ..\gfx\sprites.txt spriteset.bin || goto error
python ..\utils\rooms81.py ..\map\mapa.txt ..\enems\enems.txt rooms.bin rooms.h %MAP_W%,%MAP_H% %ROOM_H% || goto error
python ..\utils\scr81.py ..\gfx\title.txt title.bin || goto error
python ..\utils\scr81.py ..\gfx\ending.txt ending.bin || goto error

echo Compiling
if exist %game%.bin del %game%.bin
zcc +mk81 -vn -unsigned -m -o %game%.bin churromain.c
if not exist %game%.bin goto error
python ..\utils\p81.py %game%.bin ..\%game%.p %ROOM_H% || goto error
if exist zcc_opt.def del zcc_opt.def
goto end

:error
echo ERROR
exit /b 1

:end
endlocal
