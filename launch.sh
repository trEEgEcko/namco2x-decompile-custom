#!/bin/bash
# Start a game.
#
#   Any game also takes --fullscreen and --set KEY=VALUE (a line of its settings file, for this run only),
#   e.g.  ./launch.sh rave 2 --set widescreen=1 --set volume=50
#
#   ./launch.sh              this list
#
#   ./launch.sh prop         Prop Cycle, from the start (press 5 for a coin)
#   ./launch.sh prop 0       Prop Cycle, straight into level 0 (or 1, 2, 3)
#   ./launch.sh rave         Rave Racer (add a number for the window size: rave 3)
#   ./launch.sh tokyo        Tokyo Wars (add a number for the window size: tokyo 3)
#   ./launch.sh dirt         Dirt Dash (add a number for the window size: dirt 3)
#   ./launch.sh dirt jungle  Dirt Dash starting at a stage (city, jungle, hill, mountain, snow): the coins, stage and car are played for you
#   ./launch.sh armadillo    Armadillo Racing (add a number for the window size: armadillo 2) -- the mouse is the trackball
#   ./launch.sh ac           Air Combat 22 (add a number for the window size: ac 2)
#   ./launch.sh tc           Time Crisis (add a number for the window size: tc 2) -- the mouse is the gun
#   ./launch.sh ad           Ace Driver (add a number for the window size: ad 3)
#   ./launch.sh cc           Cyber Commando (add a number for the window size: cc 3)
#   ./launch.sh r2           Ridge Racer 2 (add a number for the window size: r2 3)
#   ./launch.sh rr1          Ridge Racer (add a number for the window size: rr1 3)
#   ./launch.sh vl           Ace Driver: Victory Lap (add a number for the window size: vl 3)
#   ./launch.sh al           Alpine Racer (add a number for the window size: al 3)
#   ./launch.sh cs           Cyber Sled (add a number for the window size: cs 2)
#   ./launch.sh rapid        Rapid River (add a number for the window size: rapid 2)
#   ./launch.sh gunmen       Gunmen Wars (add a number for the window size: gunmen 2)
#   ./launch.sh finfurl      Final Furlong (add a number for the window size: finfurl 2)
#   ./launch.sh panic        Panic Park (add a number for the window size: panic 2)
#   ./launch.sh downhill     Downhill Bikers
#   ./launch.sh 500gp        500 GP
#
# Prop Cycle keys:  5 coin, Enter start, arrow keys steer, Space pedal,
#                   P pause, Esc menu, F12 picture.
# Rave Racer keys:  5 coin, X gas, Z brake, arrow keys steer, A/S shift,
#                   V view, P pause, Esc menu, F12 picture.
# Tokyo Wars keys:  5 coin, Enter start, arrows/A D steer, Up/W forward, Down/S back,
#                   X / Z triggers, P pause, Esc menu (widescreen ...), F12 picture.
# Dirt Dash keys:   5 coin (a game costs two), Z brake, X gas (throttle), C select (view change / confirm),
#                   arrows/A D steer, Q / E shift down / up, M motion stop, P pause, Esc menu, F12 picture.
# Armadillo Racing keys: the mouse is the trackball (captured while playing; Esc releases it), click / Enter start,
#                   5 coin (a game costs four), arrows or the left stick roll the ball too, Esc menu, F2 test switch.
# Air Combat 22 keys: 5 coin (a game costs two), arrows fly (Up = nose down), A / Z throttle, Space gun, X missile,
#                   1 / Enter start / view, F2 test switch, Esc menu; pad: left stick flies, A gun, B missile, RT / LT throttle.
# (Time Crisis 2, Crisis Zone, Angler King and Motocross Go! have their own: tc2/launch.sh, crszone/launch.sh, aking/launch.sh,
#  motoxgo/launch.sh.)
# Time Crisis keys: the mouse aims, left button shoots, right button / Z is the foot pedal, 5 coin (a game costs three),
#                   F2 test switch, F8 a white border for light guns, Esc menu.
# Ace Driver keys:  5 coin (a game costs two), X gas, Z brake, arrow keys steer, A/S shift,
#                   V view, F2 test switch, Esc menu (Debug: developer screens), F12 picture.
# Cyber Commando keys: 5 coin (a game costs two), arrow keys drive (Shift + Left/Right strafe), E/D/S/F + I/K/J/L the two
#                   sticks, Z gun, X missile, C view, F2 test switch, Esc menu, F12 picture. (Cyber Sled's layout.)
# Ridge Racer 2 keys: 5 coin (a game costs three), X or Up gas (also confirms: no Start button), Z or Down brake,
#                   Left/Right steer, A/S shift, F2 test switch, 9 service, Esc menu (Debug: developer screens), F12 picture.
#                   Pad: left stick steer, A gas, B brake, shoulders shift, Back coin, Start or R3 menu.
# Cyber Sled keys:  5 coin, 1/Enter start, arrow keys drive, E/D/S/F + I/K/J/L the two levers, Z gun, X missile,
#                   C view, F2 test switch, Esc menu (Online: play against a friend), F12 picture.
# Starblade keys:   5 coin (a game costs two), 1/Enter start, the mouse / arrow keys / left stick aim, mouse buttons / Left Ctrl / Z /
#                   Space fire, F2 test switch, Esc menu, F12 picture.

# THE PLAY OPTIONS (GitHub #85): when every argument is one of these the game starts in its window with them -- a window-scale
# number, --fullscreen, --set KEY=VALUE (any line of the game's settings file, this run only). Anything else passes to the program.
play_args() {
    SCALE=""; PARGS=()
    while [ $# -gt 0 ]; do
        case "$1" in
            [0-9]|[1-9][0-9]) SCALE=$1 ;;
            --window) ;;
            --fullscreen|--set=*) PARGS+=("$1") ;;
            --set) [ $# -ge 2 ] || return 1; PARGS+=("$1" "$2"); shift ;;
            *) return 1 ;;
        esac
        shift
    done
    return 0
}

set -e
cd "$(dirname "$0")"

# Rebuild if the code changed. rebuild DIR TARGET
rebuild() {
    local bin="$1/build/$2"
    if [ ! -x "$bin" ] || [ -n "$(find "$1/src" "$1/include" "$1/CMakeLists.txt" -newer "$bin" -print -quit 2>/dev/null)" ]; then
        echo "Rebuilding..."
        cmake --build "$1/build" --target "$2" -j"$(nproc)" >/dev/null
    fi
}

game="${1:-}"
[ $# -gt 0 ] && shift
case "$game" in
    prop|propcycle)
        if [ ! -f build/CMakeCache.txt ]; then
            echo "Prop Cycle is not built yet. Run:  ./build.sh /path/to/propcycl.zip"; exit 1
        fi
        rebuild . propcycl
        case "${1:-}" in
            0|1|2|3) c="$1"; shift; exec ./build/propcycl extracted/ --autostart "$c" "$@" ;;
            *)       exec env PROPCYCL_NO_AUTOSTART=1 ./build/propcycl extracted/ "$@" ;;
        esac
        ;;
    rave|raverace)
        if [ ! -f raverace/build/CMakeCache.txt ]; then
            echo "Rave Racer is not built yet. Run:  raverace/build.sh /path/to/raverace.zip /path/to/namcoc74.zip"; exit 1
        fi
        rebuild raverace rr
        cd raverace
        if play_args "$@"; then
            exec ./build/rr extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/rr extracted "$@"
        ;;
    tokyo|tokyowar)
        if [ ! -f tokyowar/build/CMakeCache.txt ]; then
            echo "Tokyo Wars is not built yet. Run:  tokyowar/build.sh /path/to/tokyowar.zip"; exit 1
        fi
        rebuild tokyowar tw
        cd tokyowar
        if play_args "$@"; then
            exec ./build/tw extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/tw extracted "$@"
        ;;
    dirt|dirtdash)
        if [ ! -f dirtdash/build/CMakeCache.txt ]; then
            echo "Dirt Dash is not built yet. Run:  dirtdash/build.sh /path/to/dirtdash.zip"; exit 1
        fi
        rebuild dirtdash dd
        cd dirtdash
        stage=""; rest=()
        while [ $# -gt 0 ]; do
            case "$1" in
                --stage)   stage="${2:-}"; shift; [ $# -gt 0 ] && shift ;;
                --stage=*) stage="${1#--stage=}"; shift ;;
                city|jungle|hill|mountain|snow) stage="$1"; shift ;;
                *) rest+=("$1"); shift ;;
            esac
        done
        set -- ${rest[@]+"${rest[@]}"}
        if play_args "$@"; then
            exec ./build/dd extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"} ${stage:+--stage "$stage"}
        fi
        exec ./build/dd extracted "$@" ${stage:+--stage "$stage"}
        ;;
    am|armadillo|adillor)
        if [ ! -f adillor/build/CMakeCache.txt ]; then
            echo "Armadillo Racing is not built yet. Run:  adillor/build.sh /path/to/adillor.zip"; exit 1
        fi
        rebuild adillor am
        cd adillor
        if play_args "$@"; then
            exec ./build/am extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/am extracted "$@"
        ;;
    ac|airco22|aircombat)
        if [ ! -f airco22/build/CMakeCache.txt ]; then
            echo "Air Combat 22 is not built yet. Run:  airco22/build.sh /path/to/airco22b.zip"; exit 1
        fi
        rebuild airco22 ac
        cd airco22
        if play_args "$@"; then
            exec ./build/ac extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/ac extracted "$@"
        ;;
    tc|timecris)
        if [ ! -f timecris/build/CMakeCache.txt ]; then
            echo "Time Crisis is not built yet. Run:  timecris/build.sh /path/to/timecris.zip"; exit 1
        fi
        rebuild timecris tc
        cd timecris
        if play_args "$@"; then
            exec ./build/tc extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/tc extracted "$@"
        ;;
    ad|ace|acedriver)
        if [ ! -f acedriver/build/CMakeCache.txt ]; then
            echo "Ace Driver is not built yet. Run:  acedriver/build.sh /path/to/acedrive.zip /path/to/namcoc74.zip"; exit 1
        fi
        rebuild acedriver ad
        cd acedriver
        if play_args "$@"; then
            exec ./build/ad extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/ad extracted "$@"
        ;;
    cc|commando|cybrcomm|cybercommando)
        if [ ! -f cybrcomm/build/CMakeCache.txt ]; then
            echo "Cyber Commando is not built yet. Run:  cybrcomm/build.sh /path/to/cybrcomm.zip /path/to/namcoc74.zip"; exit 1
        fi
        rebuild cybrcomm cc
        cd cybrcomm
        if play_args "$@"; then
            exec ./build/cc extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/cc extracted "$@"
        ;;
    r2|ridgera2|ridgeracer2|rr2)
        if [ ! -f ridgera2/build/CMakeCache.txt ]; then
            echo "Ridge Racer 2 is not built yet. Run:  ridgera2/build.sh /path/to/ridgera2.zip /path/to/namcoc74.zip"; exit 1
        fi
        rebuild ridgera2 r2
        cd ridgera2
        if play_args "$@"; then
            exec ./build/r2 extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/r2 extracted "$@"
        ;;
    al|alpiner|alpineracer)
        if [ ! -f alpiner/build/CMakeCache.txt ]; then
            echo "Alpine Racer is not built yet. Run:  alpiner/build.sh /path/to/alpinerd.zip  (and alpiner/tools/import.sh once)"; exit 1
        fi
        rebuild alpiner al
        cd alpiner
        if play_args "$@"; then
            exec ./build/al extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/al extracted "$@"
        ;;
    vl|victlap|victorylap)
        if [ ! -f victlap/build/CMakeCache.txt ]; then
            echo "Victory Lap is not built yet. Run:  victlap/build.sh /path/to/victlap.zip /path/to/namcoc74.zip  (and victlap/tools/import.sh once)"; exit 1
        fi
        rebuild victlap vl
        cd victlap
        if play_args "$@"; then
            exec ./build/vl extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/vl extracted "$@"
        ;;
    rr1|ridgerac|ridgeracer)
        if [ ! -f ridgerac/build/CMakeCache.txt ]; then
            echo "Ridge Racer is not built yet. Run:  ridgerac/build.sh /path/to/ridgerac.zip /path/to/namcoc74.zip  (and ridgerac/tools/import.sh once)"; exit 1
        fi
        rebuild ridgerac rg
        cd ridgerac
        if play_args "$@"; then
            exec ./build/rg extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/rg extracted "$@"
        ;;
    cs|cybsled|cybersled)
        if [ ! -f cybsled/build/CMakeCache.txt ]; then
            echo "Cyber Sled is not built yet. Run:  cybsled/build.sh /path/to/cybsled.zip /path/to/namcoc67.zip /path/to/namcoc68.zip"; exit 1
        fi
        # not rebuild(): the two lifted 68000 programs need ~3 GB of gcc each, so they are compiled one at a time (-j1)
        if [ ! -x cybsled/build/cs21 ] || [ -n "$(find cybsled/src cybsled/CMakeLists.txt -newer cybsled/build/cs21 -print -quit 2>/dev/null)" ]; then
            echo "Rebuilding..."
            cmake --build cybsled/build --target cs21 -j1 >/dev/null
        fi
        cd cybsled
        if play_args "$@"; then
            exec ./build/cs21 extracted --window $SCALE ${PARGS[@]+"${PARGS[@]}"}
        fi
        exec ./build/cs21 extracted "$@"
        ;;
    rapid|rapidrvr|rapidriver)
        if [ ! -f rapidrvr/build/CMakeCache.txt ]; then
            echo "Rapid River is not built yet. Run:  rapidrvr/build.sh /path/to/rapidrvr.zip /path/to/namco_asca1.zip  (with N22TOOLS set, the first time)"; exit 1
        fi
        rebuild rapidrvr rapidrvr
        cd rapidrvr
        exec ./build/rapidrvr --window "$@"
        ;;
    downhill|downhillu|dh|downhillbikers)
        if [ ! -f downhill/build/CMakeCache.txt ]; then
            echo "Downhill Bikers is not built yet. Run:  downhill/build.sh /path/to/downhill.zip /path/to/namco_asca3.zip  (with N22TOOLS set, the first time)"; exit 1
        fi
        rebuild downhill downhill
        cd downhill
        exec ./build/downhill --window "$@"
        ;;
    500gp|gp|500|gp500)
        if [ ! -f 500gp/build/CMakeCache.txt ]; then
            echo "500 GP is not built yet. Run:  500gp/build.sh /path/to/500gp.zip  (with N22TOOLS set, the first time)"; exit 1
        fi
        rebuild 500gp 500gp
        cd 500gp
        exec ./build/500gp --window "$@"
        ;;
    panic|panicprk|panicpark)
        if [ ! -f panicprk/build/CMakeCache.txt ]; then
            echo "Panic Park is not built yet. Run:  panicprk/build.sh /path/to/panicprk.zip /path/to/namco_asca3a.zip  (with N22TOOLS set, the first time)"; exit 1
        fi
        rebuild panicprk panicprk
        cd panicprk
        exec ./build/panicprk --window "$@"
        ;;
    finfurl|ff|finalfurlong)
        if [ ! -f finfurl/build/CMakeCache.txt ]; then
            echo "Final Furlong is not built yet. Run:  finfurl/build.sh /path/to/finfurl.zip /path/to/namco_asca1.zip  (with N22TOOLS set, the first time)"; exit 1
        fi
        rebuild finfurl finfurl
        cd finfurl
        exec ./build/finfurl --window "$@"
        ;;
    gunmen|gunwars|gunmenwars)
        if [ ! -f gunwars/build/CMakeCache.txt ]; then
            echo "Gunmen Wars is not built yet. Run:  gunwars/build.sh /path/to/gunwars.zip /path/to/namco_asca5.zip  (with N22TOOLS set, the first time)"; exit 1
        fi
        rebuild gunwars gunwars
        cd gunwars
        exec ./build/gunwars --window "$@"
        ;;
    *)
        sed -n '2,47p' "$0" | sed 's/^# \?//'
        ;;
esac
