#!/bin/bash
# Driver's Eyes: run headless, take the first trap's target as a seed (master or slave), regen, again -- until a run has no trap.
#   N22TOOLS=... [HUNT_ARGS="--coin 1800 --start 1900 --play 2000"] driveyes/tools/hunt.sh [FRAMES [ROUNDS]]
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/tools/game.sh"
FR=${1:-3000}; RO=${2:-10}
RUN=./$EXE; [ -f "$HERE/build/$EXE.exe" ] && RUN=./$EXE.exe
LOG="$HERE/build/$GAME.log"
for ((r = 1; r <= RO; r++)); do
    rm -f "$LOG"
    ( cd "$HERE/build" && S21_TRAPREGS=1 $RUN ../extracted --frames $FR --stats 500 $HUNT_ARGS > /dev/null 2>> "$LOG" )   # (Windows writes the log itself)
    t=$(grep -a -m1 "^\[TRAP\]" "$LOG")
    [ -z "$t" ] && { echo "round $r: no trap in $FR frames"; tail -2 "$LOG"; exit 0; }
    echo "round $r: $t"
    a=$(echo "$t" | sed -n 's/.*-> 0x0*\([0-9A-Fa-f]*\).*/\1/p')
    at=$(echo "$t" | sed -n 's/.* at 0x0*\([0-9A-Fa-f]*\) .*/\1/p' | tr 'A-F' 'a-f')
    c=m; grep -q "^I $at " "$HERE/${PFX}s.pcode" && ! grep -q "^I $at " "$HERE/${PFX}m.pcode" && c=s   # the program with that instruction
    grep -a -m1 "\] trap " "$LOG" | grep -q "cs21-slave" && c=s     # S21_TRAPREGS names the CPU outright
    grep -a -m1 "\] trap " "$LOG" | grep -q "cs21-master" && c=m
    [ -z "$a" ] && { echo "cannot read the target"; exit 1; }
    grep -qix "0*$a" "$HERE/seeds_$c.txt" 2>/dev/null && { echo "seed $a already in seeds_$c.txt: Ghidra did not take it"; exit 1; }
    echo "$a" >> "$HERE/seeds_$c.txt"
    "$HERE/tools/regen.sh" $c || exit 1
done
