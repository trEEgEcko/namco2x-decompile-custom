# winrun/tools/set.sh -- sourced by the other tools: which Winning Run (WR_SET=winrun|winrungp|winrun91, default winrun) and its
# places. HERE and ROOT must be set.
SET=${WR_SET:-winrun}
case $SET in
    winrun)   PFX=wr; EXE=wrn ;;                             # the Ghidra projects: <PFX>m, <PFX>s, <PFX>g; the program (Windows: EXE.exe)
    winrungp) PFX=wg; EXE=wrngp ;;
    winrun91) PFX=w9; EXE=wrn91 ;;
    *) echo "WR_SET must be winrun, winrungp or winrun91" >&2; exit 1 ;;
esac
WD="$HERE/work/$SET"                                         # program images, p-code (made: not in the repository)
SEEDS="$HERE/seeds/$SET"                                     # seeds: seeds/<set>_m.txt, _s.txt, _g.txt (in the repository)
GEN="$HERE/gen/$SET"
BUILD="$HERE/build-$SET"
ROMS="$HERE/extracted/$SET"
LOG="$BUILD/$SET.log"
cpu_names() {                                                # $1 = m|s|g -> bin p base
    case $1 in m) bin=master.bin; p=${PFX}m; base=cm ;; s) bin=slave.bin; p=${PFX}s; base=cs ;; g) bin=gpu.bin; p=${PFX}g; base=cg ;; esac
}
