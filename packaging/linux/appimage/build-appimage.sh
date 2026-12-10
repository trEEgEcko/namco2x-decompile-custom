#!/bin/sh
# One AppImage per game from a staged tree (packaging/linux/pkg/build-stage.sh):
#   build-appimage.sh STAGE OUTDIR [APPIMAGETOOL]
# Built in Ubuntu 22.04 (WSL on Windows: Ubuntu-22.04; glibc 2.35 / SDL 2.0.20 baseline), so the files run on the Steam Deck (SteamOS),
# Ubuntu 22.04+, Mint, Debian 12+, Fedora, Arch ... SDL2 is NOT taken from the image if the system has one (the Deck's own SDL2 carries
# Steam Input); the copy in the image is the fallback. NO GAME DATA: the ROM zips go in ~/.local/share/namco-2x-systems/<game>/roms/ (the
# same folders as the .deb) or next to the AppImage, see README.txt in the image.
# The names carry no version (PanicPark-x86_64.AppImage): an update overwrites the file and a Steam shortcut keeps working.
set -e
STAGE=$(cd "$1" && pwd); OUT=$2
TOOL=${3:-${APPIMAGETOOL:-$HOME/.cache/namco-2x/appimagetool-x86_64.AppImage}}
[ -x "$TOOL" ] || { echo "build-appimage.sh: appimagetool not found at $TOOL (packaging/linux/release-linux.sh downloads it)"; exit 1; }
[ -s "$STAGE/.games" ] || { echo "build-appimage.sh: $STAGE has no games (run build-stage.sh first)"; exit 1; }
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
SDL=$(ldconfig -p | awk '/libSDL2-2.0.so.0 /{print $NF; exit}')
[ -n "$SDL" ] || { echo "no libSDL2-2.0.so.0 to bundle (sudo apt install libsdl2-2.0-0)"; exit 1; }
LIB="$STAGE/usr/lib/namco-2x-systems"
TMP=$(mktemp -d)
while IFS='|' read -r keys folder target bin app icon data title zips extra style desc; do
    AD="$TMP/$app.AppDir"
    mkdir -p "$AD/usr/lib/namco-2x-systems" "$AD/usr/lib/bundled" "$AD/usr/share/doc/namco-2x-systems"
    cp "$LIB/$bin" "$LIB/namco-2x-launch" "$AD/usr/lib/namco-2x-systems/"
    grep "^$(printf %s "$keys" | sed 's/[][\.*^$]/\\&/g')|" "$STAGE/.games" > "$AD/usr/lib/namco-2x-systems/games.list"   # its own line only
    [ "$folder" = aking ] && cp "$LIB/aking_subtitles.txt" "$AD/usr/lib/namco-2x-systems/"
    [ -d "$LIB/fonts" ] && cp -r "$LIB/fonts" "$AD/usr/lib/namco-2x-systems/"     # the menu's font (s23/src/eng/eng_ui.c)
    cp -L "$SDL" "$AD/usr/lib/bundled/libSDL2-2.0.so.0"
    cp -r "$STAGE/usr/share/doc/namco-2x-systems/"* "$AD/usr/share/doc/namco-2x-systems/"
    cp "$STAGE/usr/share/applications/$icon.desktop" "$AD/$icon.desktop"
    cp "$STAGE/usr/share/icons/hicolor/256x256/apps/$icon.png" "$AD/$icon.png"; cp "$AD/$icon.png" "$AD/.DirIcon"
    cat > "$AD/AppRun" <<RUN
#!/bin/sh
# $title: started through the same launcher as the .deb (ROM folder, first-run unpack, settings under ~/.local/share/namco-2x-systems/)
HERE=\$(dirname "\$(readlink -f "\$0")")
export NAMCO2X_LIB="\$HERE/usr/lib/namco-2x-systems" NAMCO2X_APPIMAGE=1
# SDL2: the system's if there is one (SteamOS has it, with Steam Input), else the copy in this image
LDC=\$(command -v ldconfig || echo /sbin/ldconfig)
if ! "\$LDC" -p 2>/dev/null | grep -q 'libSDL2-2.0.so.0'; then
    export LD_LIBRARY_PATH="\$HERE/usr/lib/bundled\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"
fi
exec "\$HERE/usr/lib/namco-2x-systems/namco-2x-launch" ${keys%%,*} "\$@"
RUN
    chmod 755 "$AD/AppRun"
    # the .desktop's Exec is the AppImage itself
    sed -i "s|^Exec=.*|Exec=AppRun|" "$AD/$icon.desktop"
    ARCH=x86_64 "$TOOL" --appimage-extract-and-run --no-appstream ${APPIMAGE_RUNTIME:+--runtime-file "$APPIMAGE_RUNTIME"} "$AD" "$OUT/$app-x86_64.AppImage" >"$TMP/$app.log" 2>&1 \
        || { cat "$TMP/$app.log"; exit 1; }
    echo "$OUT/$app-x86_64.AppImage"
done < "$STAGE/.games"

# the game launcher: GameLauncher-x86_64.AppImage, put beside the games' AppImages (it finds and starts them; the ROM folder and the
# settings are the games' own: ~/.local/share/namco-2x-systems/, or namco-2x-systems-data beside the AppImages)
if [ -x "$LIB/namco-2x-launcher" ]; then
    AD="$TMP/GameLauncher.AppDir"
    mkdir -p "$AD/usr/lib/namco-2x-systems" "$AD/usr/lib/bundled" "$AD/usr/share/doc/namco-2x-systems"
    cp "$LIB/namco-2x-launcher" "$AD/usr/lib/namco-2x-systems/"
    cp -r "$LIB/logos" "$LIB/fonts" "$AD/usr/lib/namco-2x-systems/"
    cp "$STAGE/.games" "$AD/usr/lib/namco-2x-systems/games.list"     # every game staged: the launcher knows their AppImages' names
    cp -L "$SDL" "$AD/usr/lib/bundled/libSDL2-2.0.so.0"
    cp -r "$STAGE/usr/share/doc/namco-2x-systems/"* "$AD/usr/share/doc/namco-2x-systems/"
    cp "$STAGE/usr/share/applications/namco-2x-launcher.desktop" "$AD/namco-2x-launcher.desktop"
    cp "$STAGE/usr/share/icons/hicolor/256x256/apps/namco-2x-launcher.png" "$AD/namco-2x-launcher.png"; cp "$AD/namco-2x-launcher.png" "$AD/.DirIcon"
    cat > "$AD/AppRun" <<'RUN'
#!/bin/sh
# The game launcher: starts the games' AppImages found beside this one (or in ~/Applications, ~/Downloads, the folder chosen in Settings)
HERE=$(dirname "$(readlink -f "$0")")
export NAMCO2X_LIB="$HERE/usr/lib/namco-2x-systems"
LDC=$(command -v ldconfig || echo /sbin/ldconfig)
if ! "$LDC" -p 2>/dev/null | grep -q 'libSDL2-2.0.so.0'; then
    export LD_LIBRARY_PATH="$HERE/usr/lib/bundled${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
exec "$HERE/usr/lib/namco-2x-systems/namco-2x-launcher" "$@"
RUN
    chmod 755 "$AD/AppRun"
    sed -i "s|^Exec=.*|Exec=AppRun|" "$AD/namco-2x-launcher.desktop"
    ARCH=x86_64 "$TOOL" --appimage-extract-and-run --no-appstream ${APPIMAGE_RUNTIME:+--runtime-file "$APPIMAGE_RUNTIME"} "$AD" "$OUT/GameLauncher-x86_64.AppImage" >"$TMP/GameLauncher.log" 2>&1 \
        || { cat "$TMP/GameLauncher.log"; exit 1; }
    echo "$OUT/GameLauncher-x86_64.AppImage"
fi
rm -rf "$TMP"
