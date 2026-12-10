# s21_tools.sh -- sourced by the System 21 games' tools (starblad, solvalou, aircomb, driveyes: tools/import.sh, regen.sh; winrun's too).
# Ghidra and Java on Windows (MSYS2 / MINGW64) or Linux, the System 21 rules of SeedTables.java (N22_S21_RULES=1), and the steps:
#   s21_ghidra import|regen <project> <program image> <seeds file> <p-code out>     (a fresh project, or the existing one again)
#   s21_callret <p-code> <program image>      the calls whose return point is no instruction (seeds: Ghidra took the callee for one that
#                                              never returns -- in a fresh project Starblade's master lost 11 of them, its game crashed there)
#   s21_lift <p-code> <gen folder> <base> <program image>                          (paths relative to the top folder)
# N22TOOLS = the tools folder: ghidra_12.1.4_PUBLIC, jdk-21.0.12.1+1 (Windows) and the Ghidra project folder work/
T="${N22TOOLS:?set N22TOOLS to the tools folder (ghidra_12.1.4_PUBLIC, jdk-21.0.12.1+1, work/), e.g. export N22TOOLS=/e/n2xtools}"
WORK=$T/work
GH=$T/ghidra_12.1.4_PUBLIC
S21_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
mkdir -p "$WORK/scripts"
if command -v cygpath >/dev/null 2>&1; then           # Windows: MSYS2 / MINGW64
    TW="$(cygpath -w "$T")"; WW="$TW\\work"; SEP='\'
    export JAVA_HOME="$TW\\jdk-21.0.12.1+1"
    export PATH="$T/jdk-21.0.12.1+1/bin:$PATH"
    HEADLESS="$GH/support/analyzeHeadless.bat"
    PY=python
else                                                  # Linux: the system's Java 21 (or $JAVA_HOME)
    WW="$WORK"; SEP='/'
    [ -d "$T/jdk-21.0.12.1+1" ] && export JAVA_HOME="$T/jdk-21.0.12.1+1" && export PATH="$JAVA_HOME/bin:$PATH"
    HEADLESS="$GH/support/analyzeHeadless"
    PY=python3
fi
export N22_S21_RULES=1
cp "$S21_ROOT/tools/gen/ghidra/"*.java "$WORK/scripts/"

s21_ghidra() {   # import|regen project image seeds pcode
    local how=$1 p=$2 img=$3 seeds=$4 out=$5
    touch "$seeds"; cp "$seeds" "$WORK/${p}_seeds.txt"
    if [ "$how" = import ]; then
        cp "$img" "$WORK/$p.bin"
        rm -rf "${WORK:?}/${p:?}.gpr" "${WORK:?}/${p:?}.rep"
        ( cd "$WORK" && "$HEADLESS" "$WW" $p -import "$WW${SEP}$p.bin" \
            -loader BinaryLoader -processor 68000:BE:32:MC68020 -scriptPath "$WW${SEP}scripts" -preScript SeedVectors.java \
            -postScript SeedTables.java "$WW${SEP}${p}_seeds.txt" \
            -postScript DumpPcode.java "$WW${SEP}$p.pcode" > ${p}_import.log 2>&1 ) || { echo "Ghidra failed: see $WORK/${p}_import.log"; return 1; }
    else
        [ -d "$WORK/$p.rep" ] || { echo "no Ghidra project $p yet: run tools/import.sh first"; return 1; }
        ( cd "$WORK" && "$HEADLESS" "$WW" $p -process $p.bin -noanalysis -scriptPath "$WW${SEP}scripts" \
            -postScript SeedTables.java "$WW${SEP}${p}_seeds.txt" \
            -postScript DumpPcode.java "$WW${SEP}$p.pcode" > ${p}_$how.log 2>&1 ) || { echo "Ghidra failed: see $WORK/${p}_$how.log"; return 1; }
    fi
    grep -a -E "still not code|DumpPcode:" "$WORK/${p}_$how.log" | sed 's/^INFO *//; s/(GhidraScript).*//'
    cp "$WORK/$p.pcode" "$out"
}
s21_callret() { $PY -I "$S21_ROOT/tools/gen/s21_callret.py" "$1" "$2"; }
s21_lift() {     # pcode gen base image (relative to the top folder)
    mkdir -p "$S21_ROOT/$2"
    for f in "$S21_ROOT/$2/$3"_lifted*; do [ -e "$f" ] && rm -f "$f"; done
    ( cd "$S21_ROOT" && $PY -I tools/gen/lift68k.py "$1" "$2" $3 4 "$4" | grep -v "untranslated\|CALLOTHER" )
}
# import, then while calls lack a return point: seed them, import again (a fresh project each time, so the seeds file alone decides)
s21_import_all() {   # project image seeds pcode
    local k new
    for k in 1 2 3 4 5 6 7 8; do
        s21_ghidra import "$1" "$2" "$3" "$4" || return 1
        new=$(s21_callret "$4" "$2")
        [ -z "$new" ] && return 0
        echo "  calls without a return point, seeded: $(echo $new | tr '\n' ' ')"
        for a in $new; do echo "$a" >> "$3"; done
    done
}
s21_build() {    # build folder, program (the game's own name: star, wrn ...): rebuild when the folder exists (ninja or make)
    if [ -f "$1/build.ninja" ]; then ninja -C "$1" $2 2>&1 | grep -E ' error|Linking' || true
    elif [ -f "$1/Makefile" ]; then make -C "$1" $2 -j"${JOBS:-2}" 2>&1 | grep -E ' error|Linking' || true; fi
}
