#!/bin/bash
# Build Starblade (Namco System 21).
#
#   ./build.sh /path/to/starblad.zip /path/to/namcoc67.zip /path/to/namcoc68.zip     first time
#   ./build.sh                                                     later: just rebuild
#
# The ROM sets are MAME's: starblad.zip, namcoc67.zip, namcoc68.zip. They are not included: you need your own copy. Without paths
# this looks in this folder, roms/, the folder above, its roms/ and ~/Downloads. Missing tools? Run ../install-deps.sh.
# The game's two 68000 programs are translated from the ROMs with Ghidra the first time (tools/import.sh: set N22TOOLS to the folder
# with ghidra_12.1.4_PUBLIC and work/); the generated C (gen/) is never part of the repository.
set -e
ARGS=()
for a in "$@"; do ARGS+=("$(realpath -m -- "$a")"); done
set -- "${ARGS[@]}"
cd "$(dirname "$0")"
fail() { printf '\n*** %s\n\n' "$*" >&2; exit 1; }
for t in gcc cmake pkg-config python3; do
    command -v "$t" >/dev/null 2>&1 || fail "'$t' is not installed. Run ../install-deps.sh first."
done
pkg-config --exists sdl2 || fail "SDL2 development files are missing. Run ../install-deps.sh first."
. tools/game.sh
python3 -I ../tools/gen/s21_prepare.py . "$ZIPS" "$PM" "$PS" "$@" || exit 1
if [ ! -f gen/cm_lifted_tab.c ] || [ ! -f gen/cs_lifted_tab.c ]; then
    [ -n "$N22TOOLS" ] || fail "The 68000 programs are not translated yet (gen/). Set N22TOOLS to your Ghidra tools folder and run this again
    (or run tools/import.sh)."
    tools/import.sh
fi
if [ -f build/CMakeCache.txt ] && ! grep -q 'CMAKE_C_COMPILER:[A-Z]*=.*gcc' build/CMakeCache.txt; then
    rm -rf build
fi
cmake -S . -B build -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --target $EXE -j2
printf '\nDone! Start the game with:   build/%s extracted --window   (Windows: build\\%s.exe)\n\n' $EXE $EXE
