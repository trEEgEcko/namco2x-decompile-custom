#!/bin/bash
# Build Winning Run (Namco System 21): one of its three sets, each its own program in build-<set>/.
#
#   ./build.sh winrun|winrungp|winrun91 /path/to/<set>.zip /path/to/namcoc65.zip     first time
#   ./build.sh winrun|winrungp|winrun91                                               later: just rebuild
#
# winrun = Winning Run, winrungp = Winning Run Suzuka Grand Prix, winrun91 = Winning Run '91 (MAME's zips, each with namcoc65.zip;
# not included: you need your own copy). Without paths this looks in this folder, roms/, the folder above, its roms/ and ~/Downloads.
# The set's three 68000 programs are translated from the ROMs with Ghidra the first time (tools/import.sh: set N22TOOLS to the folder
# with ghidra_12.1.4_PUBLIC and work/); the generated C (gen/<set>/) is never part of the repository.
set -e
SET=${1:-winrun}; shift || true
case $SET in winrun) EXE=wrn ;; winrungp) EXE=wrngp ;; winrun91) EXE=wrn91 ;; *) printf '\n*** the set is winrun, winrungp or winrun91\n\n' >&2; exit 1 ;; esac
ARGS=()
for a in "$@"; do ARGS+=("$(realpath -m -- "$a")"); done
set -- "${ARGS[@]}"
cd "$(dirname "$0")"
fail() { printf '\n*** %s\n\n' "$*" >&2; exit 1; }
for t in gcc cmake pkg-config python3; do
    command -v "$t" >/dev/null 2>&1 || fail "'$t' is not installed. Run ../install-deps.sh first."
done
pkg-config --exists sdl2 || fail "SDL2 development files are missing. Run ../install-deps.sh first."
mkdir -p extracted/$SET
if [ -z "$(ls -A extracted/$SET 2>/dev/null)" ]; then
    python3 -I - "$SET" "$@" <<'PY' || exit 1
import os, sys, zipfile
s, given = sys.argv[1], sys.argv[2:]
where = ['.', 'roms', '..', '../roms', os.path.expanduser('~/Downloads')]
for z in (s + '.zip', 'namcoc65.zip'):
    p = next((g for g in given if os.path.basename(g).lower() == z), None) or next((os.path.join(w, z) for w in where if os.path.isfile(os.path.join(w, z))), None)
    if not p: sys.exit('*** %s not found: ./build.sh %s /path/to/%s.zip /path/to/namcoc65.zip' % (z, s, s))
    with zipfile.ZipFile(p) as f:
        for n in f.namelist():
            if not n.endswith('/'): open(os.path.join('extracted', s, os.path.basename(n)), 'wb').write(f.read(n))
    print('ROMs from', p)
PY
fi
if [ ! -f gen/$SET/cm_lifted_tab.c ] || [ ! -f gen/$SET/cs_lifted_tab.c ] || [ ! -f gen/$SET/cg_lifted_tab.c ]; then
    [ -n "$N22TOOLS" ] || fail "The 68000 programs are not translated yet (gen/$SET). Set N22TOOLS to your Ghidra tools folder and run this again
    (or run WR_SET=$SET tools/import.sh)."
    WR_SET=$SET tools/import.sh
fi
if [ -f build-$SET/CMakeCache.txt ] && ! grep -q 'CMAKE_C_COMPILER:[A-Z]*=.*gcc' build-$SET/CMakeCache.txt; then
    rm -rf build-$SET
fi
cmake -S . -B build-$SET -DWR_SET=$SET -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build-$SET --target $EXE -j2
printf '\nDone! Start the game with:   build-%s/%s extracted/%s --window   (Windows: %s.exe)\n\n' "$SET" $EXE "$SET" $EXE
