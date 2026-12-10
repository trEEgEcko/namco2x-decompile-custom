@echo off
rem Driver's Eyes on ONE MONITOR of this PC: three copies of the game (the left, right and centre boards), linked over this PC, each
rem a borderless window filling a third of the monitor, so the three screens meet edge to edge. The centre copy has the sound and
rem takes the keyboard / wheel. Closing one closes all three.
cd /d "%~dp0"
set "EXE=driv.exe"
if not exist "%EXE%" set "EXE=build\driv.exe"
set "N22_ONE_PC=1"
set "DE_SPLIT=L"
start "" "%EXE%" extracted --window --screen left --link 2 --link-cabinets 3 --mute
set "DE_SPLIT=R"
start "" "%EXE%" extracted --window --screen right --link 3 --link-cabinets 3 --mute
set "DE_SPLIT=C"
start "" "%EXE%" extracted --window --screen centre --link 1 --link-cabinets 3
