#!/bin/bash
# Driver's Eyes: Ghidra (tables + seeds) -> p-code -> lifted C -> build, re-reading the projects tools/import.sh made.
#   driveyes/tools/regen.sh [m|s]      (both when no argument; seeds in driveyes/seeds_m.txt / seeds_s.txt)
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/tools/game.sh"
. "$HERE/../tools/gen/s21_tools.sh"
for c in ${1:-m s}; do
    cpu_names $c
    s21_ghidra regen $p "$HERE/$bin" "$HERE/seeds_$c.txt" "$HERE/$p.pcode"
    s21_lift $GAME/$p.pcode $GAME/gen $base $GAME/$bin
done
s21_build "$HERE/build" $EXE
