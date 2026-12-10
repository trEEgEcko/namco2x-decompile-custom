#!/bin/bash
# Winning Run: Ghidra (tables + seeds) -> p-code -> lifted C -> build, re-reading the projects tools/import.sh made.
#   N22TOOLS=... [WR_SET=winrun|winrungp|winrun91] winrun/tools/regen.sh [m|s|g]    (all three when no argument; seeds in seeds/<set>_<cpu>.txt)
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/tools/set.sh"
. "$HERE/../tools/gen/s21_tools.sh"
for c in ${1:-m s g}; do
    cpu_names $c
    s21_ghidra regen $p "$WD/$bin" "${SEEDS}_$c.txt" "$WD/$p.pcode"
    s21_lift winrun/work/$SET/$p.pcode winrun/gen/$SET $base winrun/work/$SET/$bin
done
s21_build "$BUILD" $EXE
