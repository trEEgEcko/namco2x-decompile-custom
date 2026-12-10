#!/bin/bash
# Winning Run: a FRESH Ghidra project for each 68000 program (master, slave, GPU) of one set, then lifted C (and the build, when its
# build folder exists). A call whose return point Ghidra left out is seeded and the program imported again (../tools/gen/s21_tools.sh).
# Later rounds: tools/regen.sh. Windows (MSYS2 / MINGW64) or Linux:
#   N22TOOLS=... [WR_SET=winrun|winrungp|winrun91] winrun/tools/import.sh [m|s|g]     (all three when no argument)
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/tools/set.sh"
. "$HERE/../tools/gen/s21_tools.sh"
$PY -I "$HERE/tools/bins.py" "$ROMS" "$SET" "$WD"
for c in ${1:-m s g}; do
    cpu_names $c
    s21_import_all $p "$WD/$bin" "${SEEDS}_$c.txt" "$WD/$p.pcode"
    s21_lift winrun/work/$SET/$p.pcode winrun/gen/$SET $base winrun/work/$SET/$bin
done
s21_build "$BUILD" $EXE
