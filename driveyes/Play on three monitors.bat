@echo off
rem Driver's Eyes on THREE MONITORS of this PC: three copies of the game (the left, right and centre boards), linked over this PC,
rem each full screen on its own monitor (L / C / R: the leftmost, middle and rightmost by where they sit on the desktop).
rem The centre copy has the sound and takes the keyboard / wheel. Closing one closes all three.
cd /d "%~dp0"
set "EXE=driv.exe"
if not exist "%EXE%" set "EXE=build\driv.exe"
set "N22_ONE_PC=1"
set "DE_DISPLAY=L"
start "" "%EXE%" extracted --fullscreen --screen left --link 2 --link-cabinets 3 --mute
set "DE_DISPLAY=R"
start "" "%EXE%" extracted --fullscreen --screen right --link 3 --link-cabinets 3 --mute
set "DE_DISPLAY=C"
start "" "%EXE%" extracted --fullscreen --screen centre --link 1 --link-cabinets 3
