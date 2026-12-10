#!/bin/bash
# Winning Run: run one set headless; the first trap's target becomes a seed (master, slave or GPU) and is lifted again, a DSP stop's
# address goes into tools/gen/<set>_dsp.cov (a 6809 stop's into tools/gen/<set>_6809.cov) and that chip is translated again --
# round after round until a run has none of them.
#   N22TOOLS=... [WR_SET=...] [HUNT_ARGS="--coin 1800 --start 1900 --play 2000"] winrun/tools/hunt.sh [FRAMES [ROUNDS]]
HERE="$(cd "$(dirname "$0")/.." && pwd)"
. "$HERE/tools/set.sh"
FR=${1:-3000}; RO=${2:-10}
build() { ninja -C "$BUILD" $EXE 2>&1 | grep -E ' error'; }   # (MSYS2 MINGW64 or Linux)
RUN=./$EXE; [ -f "$BUILD/$EXE.exe" ] && RUN=./$EXE.exe
RD="$ROMS"; command -v cygpath >/dev/null 2>&1 && RD="$(cygpath -m "$ROMS")"
for ((r = 1; r <= RO; r++)); do
    ( cd "$BUILD" && rm -f "$SET.log" && S21_TRAPREGS=1 $RUN "$RD" --frames $FR --stats $FR $HUNT_ARGS > /dev/null 2>> "$LOG" )   # (Windows writes the log itself)
    # the exe may return before its log is complete: wait for the run's last line (its frame count, or the stop)
    for ((w = 0; w < 600; w++)); do grep -a -q -F -e "frame $FR:" -e "-- stopping" "$LOG" 2>/dev/null && break; sleep 0.2; done
    d=$(grep -a -m1 -F "the DSP stopped" "$LOG" | sed -n 's/.*no translation for this address at \([0-9A-Fa-f]*\).*/\1/p')
    if [ -n "$d" ]; then
        echo "round $r: DSP at $d"
        grep -qix "$d" "$HERE/tools/gen/${SET}_dsp.cov" && { echo "DSP address $d already in ${SET}_dsp.cov"; exit 1; }
        echo "$d" >> "$HERE/tools/gen/${SET}_dsp.cov"; build; continue
    fi
    d=$(grep -a -m1 -F "TRANSLATED 6809" "$LOG" | sed -n 's/.*no translation for this address at \([0-9A-Fa-f]*\) (bank \([0-9]\)).*/\1 \2/p')
    if [ -n "$d" ]; then                                    # the sound CPU: the fixed window (0xC000..) takes no bank
        pc=${d% *}; bk=${d#* }; [ $((16#$pc)) -ge $((16#C000)) ] && e=$pc || e="$pc $bk"
        echo "round $r: 6809 at $e"
        grep -qix "$e" "$HERE/tools/gen/${SET}_6809.cov" && { echo "6809 address $e already in ${SET}_6809.cov"; exit 1; }
        echo "$e" >> "$HERE/tools/gen/${SET}_6809.cov"; build; continue
    fi
    t=$(grep -a -m1 -F "[TRAP]" "$LOG")
    [ -z "$t" ] && { echo "round $r: no trap in $FR frames"; tail -2 "$LOG"; exit 0; }
    echo "round $r: $t"
    a=$(echo "$t" | sed -n 's/.*-> 0x0*\([0-9A-Fa-f]*\).*/\1/p')
    c=m                                                     # which CPU: S21_TRAPREGS names it
    grep -a -m1 -F "] trap " "$LOG" | grep -q -F "cs21-slave" && c=s
    grep -a -m1 -F "] trap " "$LOG" | grep -q -F "cs21-gpu" && c=g
    [ -z "$a" ] && { echo "cannot read the target"; exit 1; }
    grep -qix "0*$a" "${SEEDS}_$c.txt" 2>/dev/null && { echo "seed $a already in seeds/${SET}_$c.txt: Ghidra did not take it"; exit 1; }
    mkdir -p "$HERE/seeds"; echo "$a" >> "${SEEDS}_$c.txt"
    "$HERE/tools/regen.sh" $c || exit 1
done
