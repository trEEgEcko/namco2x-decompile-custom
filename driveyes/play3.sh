#!/bin/bash
# Driver's Eyes on this PC (Linux): three copies of the game (the left, right and centre boards), linked over this PC.
#   ./play3.sh monitors     each full screen on its own monitor (the leftmost, middle and rightmost by where they sit on the desktop)
#   ./play3.sh one          on one monitor: three borderless windows, a third of it each, meeting edge to edge
# The centre copy has the sound and takes the keyboard / wheel; closing it closes the other two. (Windows: the two .bat files.)
cd "$(dirname "$0")"
EXE=./driv; [ -x "$EXE" ] || EXE=build/driv
export N22_ONE_PC=1
case ${1:-monitors} in
    one) V=DE_SPLIT; M=--window ;;
    *)   V=DE_DISPLAY; M=--fullscreen ;;
esac
env $V=L "$EXE" extracted $M --screen left --link 2 --link-cabinets 3 --mute &
env $V=R "$EXE" extracted $M --screen right --link 3 --link-cabinets 3 --mute &
env $V=C "$EXE" extracted $M --screen centre --link 1 --link-cabinets 3
kill %1 %2 2>/dev/null; wait
