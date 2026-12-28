@echo off
rem MTE MK1_81 - ZX81 16K build (Windows). comp.sh does the same on Linux.
rem Needs z88dk 1.10, and nothing else. It is in env\z88dk10-orig.zip
rem It has to be in C:\z88dk10-orig, or where the variable Z88DK says

setlocal
set game=game
cd /d "%~dp0dev"
if not defined Z88DK set Z88DK=C:\z88dk10-orig
set PATH=%Z88DK%\bin;%PATH%
set Z80_OZFILES=%Z88DK%\lib\
rem This config is ours. The stock zx81.cfg needs a library which is not in the zip
set ZCCCFG=system\
rem The converters. The games in games\ use those in src\
set U=..\utils
if not exist %U%\ts81.exe set U=..\..\..\src\utils

echo Converting assets
%U%\ts81.exe ..\gfx\tiles.txt tileset.bin
if errorlevel 1 goto error
%U%\ts81.exe ..\gfx\sprites.txt spriteset.bin
if errorlevel 1 goto error
rem The map of Aportador, if there is one, or the .txt files
set MAP=..\map\mapa.txt ..\enems\enems.txt
if exist ..\map\mapa.apor set MAP=..\map\mapa.apor -
%U%\rooms81.exe %MAP% rooms.bin rooms.h config.h
if errorlevel 1 goto error
%U%\scr81.exe ..\gfx\title.txt title.bin
if errorlevel 1 goto error
%U%\scr81.exe ..\gfx\ending.txt ending.bin
if errorlevel 1 goto error
if not exist ..\script\script.spt goto noscript
%U%\msc4.exe in=..\script\script.spt v=3 target=zx81 interpreter=msc.h text=text.bin
if errorlevel 1 goto error
:noscript

echo Compiling
if exist %game%.bin del %game%.bin
zcc +mk81 -vn -unsigned -m -o %game%.bin churromain.c
if not exist %game%.bin goto error
%U%\p81.exe %game%.bin ..\%game%.p config.h
if errorlevel 1 goto error
if exist zcc_opt.def del zcc_opt.def
goto end

:error
echo ERROR
exit /b 1

:end
endlocal
