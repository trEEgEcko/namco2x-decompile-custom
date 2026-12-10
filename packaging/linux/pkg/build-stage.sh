#!/bin/bash
# Build the games of packaging/linux/games.list and lay out the installed files (what the .deb installs, what each AppImage carries).
#   build-stage.sh SRC STAGE [GAME ...]       GAME = a key or folder of games.list (default: every game)
# SRC is a source tree in which every game has been built ONCE before (on Windows with MSYS2 or on Linux, with its build.sh): each game's
# extracted/ (the chips, from your ROM zips) and, for the ports translated with Ghidra, its gen/ must be there. Each game is built here
# again for Linux in FOLDER/build-linux (Release with debug info, then stripped), so a Windows build/ folder is left alone.
# The ROMs are read at BUILD time only (the sound / DSP / sub-CPU programs are translated from them) and never copied into STAGE.
# Environment:
#   JOBS=n         parallel compiles for the System 23 / engine games (default 2: each translated part needs ~1 GB of gcc)
#   HEAVY_JOBS=n   for the System 21 / 22 games whose single translated file needs 2.5-4.5 GB of gcc (default 1)
#   CLEAN=1        delete each game's build-linux/ once its binary is staged (default 1: ~0.2-1.1 GB each; CLEAN=0 keeps them)
#   FRESH=1        start from an empty STAGE also when GAMEs are named
#   LAUNCHER=0     leave out the game launcher (default 1: built from launcher/ and staged as /usr/bin/namco-2x-launcher)
# A game that fails to build is reported at the end and left out; the others are staged. With GAMEs named, the games staged before stay
# (one game at a time, run after run, adds up to the whole set: the .deb and the AppImages are made from everything staged so far).
set -u
SRC=$(cd "$1" && pwd) || exit 1
STAGE=$2; shift 2
PKG=$(cd "$(dirname "$0")" && pwd); LIST="$PKG/../games.list"
JOBS=${JOBS:-2}; HEAVY_JOBS=${HEAVY_JOBS:-1}; CLEAN=${CLEAN:-1}
HEAVY=" raverace tokyowar dirtdash adillor timecris acedriver cybrcomm ridgera2 cybsled victlap ridgerac starblad solvalou aircomb driveyes winrun "
GEN=(); command -v ninja >/dev/null 2>&1 && GEN=(-G Ninja)
WANT=" $* "

LIBD="$STAGE/usr/lib/namco-2x-systems"; DOCD="$STAGE/usr/share/doc/namco-2x-systems"
[ "$WANT" = "  " ] || [ "${FRESH:-0}" = 1 ] || [ ! -s "$STAGE/.games" ] && rm -rf "$STAGE"     # every game: from scratch
install -d "$LIBD" "$STAGE/usr/bin" "$STAGE/usr/share/applications" "$STAGE/usr/share/icons/hicolor/256x256/apps" "$DOCD"
STAGED="$STAGE/.games"; touch "$STAGED"     # the lines of the games staged (read by build-deb.sh and build-appimage.sh; not packaged)
failed=""; skipped=""

while IFS='|' read -r keys folder target bin app icon data title zips extra style desc; do
    case "$keys" in ''|'#'*) continue ;; esac
    if [ "$WANT" != "  " ]; then
        hit=""; for k in $(echo "$keys" | tr ',' ' ') "$folder"; do case "$WANT" in *" $k "*) hit=1 ;; esac; done
        [ -n "$hit" ] || continue
    fi
    G="$SRC/$folder"; B="$G/build-linux"; EX="$G/extracted"; GD="$G/gen"; SETARG=()
    if [ -f "$G/tools/set.sh" ]; then                 # one folder, several sets, a program each (Winning Run: -DWR_SET=<set>)
        B="$G/build-linux-$data"; EX="$G/extracted/$data"; GD="$G/gen/$data"; SETARG=(-DWR_SET="$data")
    fi
    printf '\n=== %s (%s) ===\n' "$title" "$folder"
    if [ -z "$(ls -A "$EX" 2>/dev/null)" ]; then
        echo "*** $title: $folder/extracted/ is empty -- build it once with its build.sh and the ROM zips ($zips) first"
        skipped="$skipped $folder"; continue
    fi
    if [ "$folder" != . ] && ! ls "$GD"/*lifted*.c >/dev/null 2>&1; then     # a Ghidra port never translated in this tree
        echo "*** $title: $folder/gen/ has no translated program (*lifted*.c) -- build it once with its build.sh (Ghidra, see its README) first"
        skipped="$skipped $folder"; continue
    fi
    # the System 23 games' CPU images (boot / prog / sub / io / exio .bin), made from extracted/ by their build.sh: made again here, so a
    # tree whose build.sh step ran elsewhere builds too (cheap, and the same bytes)
    if grep -q "tools/make_prog.py extracted/roms extracted" "$G/build.sh" 2>/dev/null; then     # (the Ghidra ports: chips in extracted/roms/, images in extracted/;
        # the game's own first run unpacks the chips into extracted/ itself)
        ( cd "$G" && { python3 tools/make_prog.py extracted/roms extracted 2>/dev/null || python3 tools/make_prog.py extracted extracted; } >/dev/null ) \
            || { echo "*** $title: tools/make_prog.py failed"; failed="$failed $folder"; continue; }
    elif grep -q "tools/make_prog.py extracted" "$G/build.sh" 2>/dev/null; then
        ( cd "$G" && python3 tools/make_prog.py extracted >/dev/null ) || { echo "*** $title: tools/make_prog.py failed"; failed="$failed $folder"; continue; }
    fi
    j=$JOBS; case "$HEAVY" in *" $folder "*) j=$HEAVY_JOBS ;; esac
    if ! { cmake -S "$G" -B "$B" "${GEN[@]}" "${SETARG[@]}" -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPORTABLE=ON >"$B.log" 2>&1 \
           && cmake --build "$B" --target "$target" -j"$j" >>"$B.log" 2>&1; } || [ ! -x "$B/$target" ]; then
        echo "*** $title FAILED -- the last lines of $B.log:"; tail -15 "$B.log"
        failed="$failed $folder"; continue
    fi
    install -m755 -s "$B/$target" "$LIBD/$bin"
    # the newest glibc symbol it needs: 2.35 or older runs on Ubuntu 22.04 and the Steam Deck
    need=$(objdump -T "$LIBD/$bin" 2>/dev/null | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)
    echo "$title: $(du -h "$LIBD/$bin" | cut -f1), needs ${need:-?}"
    [ "$folder" = aking ] && install -m644 "$G/aking_subtitles.txt" "$LIBD/"      # read from beside the binary (s23/src/s23_subs.c)
    [ -d "$B/fonts" ] && install -d "$LIBD/fonts" && install -m644 "$B"/fonts/* "$LIBD/fonts/"   # the menu's font, beside the binary (s23/src/eng/eng_ui.c)
    # a game staged before: its new line (by its keys: Winning Run's three sets share a folder)
    { grep -v "^$keys|" "$STAGED" || true; } > "$STAGED.new"; mv "$STAGED.new" "$STAGED"
    printf '%s\n' "$keys|$folder|$target|$bin|$app|$icon|$data|$title|$zips|$extra|$style|$desc" >> "$STAGED"
    # the command (/usr/bin/ICON), the menu entry and its icon
    printf '#!/bin/sh\nexec /usr/lib/namco-2x-systems/namco-2x-launch %s "$@"\n' "${keys%%,*}" > "$STAGE/usr/bin/$icon"; chmod 755 "$STAGE/usr/bin/$icon"
    cat > "$STAGE/usr/share/applications/$icon.desktop" <<DESK
[Desktop Entry]
Type=Application
Name=$title
Comment=$desc (decompiled engine)
Exec=$icon
Icon=$icon
Terminal=false
Categories=Game;ArcadeGame;
DESK
    install -m644 "$PKG/icons/$icon.png" "$STAGE/usr/share/icons/hicolor/256x256/apps/$icon.png"
    [ "$CLEAN" = 1 ] && rm -rf "$B" "$B.log"
done < "$LIST"

install -m755 "$PKG/namco-2x-launch" "$LIBD/"

# the game launcher (launcher/): every installed game on one screen, started through namco-2x-launch (the AppImage of the launcher finds
# the games' AppImages beside it instead). Its logos and font go beside it.
if [ "${LAUNCHER:-1}" = 1 ] && [ -f "$SRC/launcher/CMakeLists.txt" ]; then
    printf '\n=== Game launcher ===\n'
    LB="$SRC/launcher/build-linux"
    if cmake -S "$SRC/launcher" -B "$LB" "${GEN[@]}" -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Release -DPORTABLE=ON >"$LB.log" 2>&1 \
       && cmake --build "$LB" --target launcher -j"$JOBS" >>"$LB.log" 2>&1 && [ -x "$LB/launcher" ]; then
        install -m755 -s "$LB/launcher" "$LIBD/namco-2x-launcher"
        install -d "$LIBD/logos" "$LIBD/fonts"
        install -m644 "$SRC/launcher/logos/"*.png "$LIBD/logos/"
        install -m644 "$SRC/third_party/fonts/"* "$LIBD/fonts/"
        printf '#!/bin/sh\nexec /usr/lib/namco-2x-systems/namco-2x-launcher "$@"\n' > "$STAGE/usr/bin/namco-2x-launcher"
        chmod 755 "$STAGE/usr/bin/namco-2x-launcher"
        cat > "$STAGE/usr/share/applications/namco-2x-launcher.desktop" <<DESK
[Desktop Entry]
Type=Application
Name=Namco 2x Games Launcher
Comment=Every installed Namco System 21 / 22 / 23 game on one screen
Exec=namco-2x-launcher
Icon=namco-2x-launcher
Terminal=false
Categories=Game;ArcadeGame;
DESK
        install -m644 "$PKG/icons/namco-2x-launcher.png" "$STAGE/usr/share/icons/hicolor/256x256/apps/namco-2x-launcher.png"
        echo "Game launcher: $(du -h "$LIBD/namco-2x-launcher" | cut -f1)"
        [ "$CLEAN" = 1 ] && rm -rf "$LB" "$LB.log"
    else
        echo "*** Game launcher FAILED -- the last lines of $LB.log:"; tail -15 "$LB.log"; failed="$failed launcher"
    fi
fi
{ grep '^#' "$LIST"; cat "$STAGED"; } > "$LIBD/games.list"; chmod 644 "$LIBD/games.list"   # the games installed only
install -m644 "$SRC/LICENSE" "$DOCD/LICENSE"
[ -d "$SRC/tc2/packaging/hotr" ] && { mkdir -p "$DOCD/hotr"; install -m644 "$SRC/tc2/packaging/hotr/"* "$DOCD/hotr/"; }   # Hook of the Reaper (recoil)

# README.txt and the note shown after installing: the fixed text with the ROM table of the games staged
roms=$(while IFS='|' read -r keys folder target bin app icon data title zips extra style desc; do
    printf '  %-26s ~/.local/share/namco-2x-systems/%s/roms/   %s%s\n' "$title:" "$data" "$(echo "$zips" | sed 's|/| or |g')" "${extra:+   (optional: $extra)}"
done < "$STAGED")
names=$(cut -d'|' -f8 "$STAGED" | paste -sd, - | sed 's/,/, /g')
{ sed -n '1,/^@ROMS@$/p' "$PKG/README.txt" | sed '$d' | sed "s|@GAMES@|$names|"; echo "$roms"; sed -n '/^@ROMS@$/,$p' "$PKG/README.txt" | sed '1d'; } > "$DOCD/README.txt"
{ echo; echo " =================================================================="; echo "  Installed: $names."
  echo "  THE GAMES NEED ROM FILES (no game data is included). Put the MAME ROM zips here:"; echo; echo "$roms"; echo
  echo "  Or start a game from the menu once: it opens its roms/ folder. Zips in ~/Downloads are found by themselves."
  echo "  (~/.local is hidden: Ctrl+H in a file manager.)   More: /usr/share/doc/namco-2x-systems/README.txt"
  echo " =================================================================="; echo; } > "$DOCD/rom-note.txt"

echo
echo "staged $(wc -l < "$STAGED") games into $STAGE"
[ -n "$skipped" ] && echo "SKIPPED (never built in this tree: no extracted/ or no gen/):$skipped"
[ -n "$failed" ] && echo "FAILED (see FOLDER/build-linux.log):$failed"
[ -s "$STAGED" ] || exit 1
exit 0
