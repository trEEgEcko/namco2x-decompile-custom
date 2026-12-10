#!/bin/bash
# Driver's Eyes: a FRESH Ghidra project for each 68000 program (master, slave), then lifted C (and the build, when build/ exists).
# A call whose return point Ghidra left out is seeded and the program imported again (tools/gen/s21_tools.sh). Later rounds (new seeds):
# tools/regen.sh. Windows (MSYS2 / MINGW64) or Linux:
#   export N22TOOLS=/e/n2xtools          (the folder with ghidra_12.1.4_PUBLIC, jdk-21.0.12.1+1 on Windows, and work/)
#   driveyes/tools/import.sh [m|s]       (both when no argument; seeds in driveyes/seeds_m.txt / seeds_s.txt)
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/tools/game.sh"
. "$HERE/../tools/gen/s21_tools.sh"
$PY -I "$S21_ROOT/tools/gen/s21_prepare.py" "$HERE" "$ZIPS" "$PM" "$PS"
for c in ${1:-m s}; do
    cpu_names $c
    s21_import_all $p "$HERE/$bin" "$HERE/seeds_$c.txt" "$HERE/$p.pcode"
    s21_lift $GAME/$p.pcode $GAME/gen $base $GAME/$bin
done
s21_build "$HERE/build" $EXE
