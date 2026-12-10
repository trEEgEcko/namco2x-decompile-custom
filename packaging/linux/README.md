# The Linux packages

`release-linux.sh` builds every game of this fork for Linux and packages it the way spacestate1's releases do:

| File | For |
|---|---|
| `<Game>-x86_64.AppImage` (one per game: `PanicPark-x86_64.AppImage`, `MotocrossGo-x86_64.AppImage` ...) | **the Steam Deck** and any 64-bit Linux, nothing to install |
| `GameLauncher-x86_64.AppImage` | the game launcher (every game on one screen): put it **beside the games' AppImages** |
| `namco-2x-systems_VERSION_amd64.deb` (every game and the game launcher) | Ubuntu 22.04+, Linux Mint 21+, LMDE 6, Debian 12+ |
| `SHA256SUMS` | the checksums of the files above |

No game data goes into any of them: the ROM zips are read at build time only (the sound, DSP and sub-CPU programs are translated from
them) and players put their own zips in `~/.local/share/namco-2x-systems/<game>/roms/` or next to the AppImage.

## Where to build: Ubuntu 22.04 (on Windows: WSL)

Build in **Ubuntu 22.04**. Its C library (glibc 2.35) is what makes the files run on the Steam Deck and on every newer distribution;
built on a newer system they would need that system's versions. On Windows, Ubuntu 22.04 runs inside WSL:

```
wsl --install -d Ubuntu-22.04                                   (PowerShell as administrator; then restart)
wsl --install -d Ubuntu-22.04 --location D:\WSL\Ubuntu          (the same on another disk, with a recent WSL: wsl --update)
```

Lifted parts need 1 to 4.5 GB of RAM each to compile: give WSL enough in `C:\Users\<you>\.wslconfig`:

```
[wsl2]
memory=12GB
swap=16GB
```

Once, in the Ubuntu terminal:

```
sudo apt update
sudo apt install build-essential cmake ninja-build pkg-config python3 python3-numpy libsdl2-dev libgl-dev zlib1g-dev rsync file curl desktop-file-utils
```

## Building

The source is the tree you already build the Windows version in: every game in it has been built once, so its `extracted/` (the
chips from your ROM zips) and, for the ports translated with Ghidra, its `gen/` are there -- nothing has to be translated again and
Ghidra is not needed. From WSL that tree is under `/mnt/<drive>/...`; the script copies it to `~/n2x-linux-src` first (without the
Windows `build/` folders), because compiling straight from a Windows disk is many times slower. Then:

```
cd /mnt/d/namco2x-decompile-custom                              (your tree; the script is in it)
packaging/linux/release-linux.sh 0.11.0f2 /mnt/d/namco2x-decompile-custom
```

or only some games (the names of `games.list`):

```
packaging/linux/release-linux.sh 0.11.0f2 /mnt/d/namco2x-decompile-custom panic mx tc2
```

**One game per run works too**: the games staged by earlier runs are kept (in `release/stage-linux/`), so running the script
again with the next game adds it, and the `.deb`, the AppImages and `SHA256SUMS` are always made from everything built so far
(`FRESH=1` starts over; a run with no game named rebuilds them all from scratch). A game named again replaces its earlier build.

The games are built one at a time, each in its own `build-linux/` folder, which is deleted once its binary is packaged
(`CLEAN=0` keeps them). `JOBS=n` sets the parallel compiles of the System 23 and engine games (default 2), `HEAVY_JOBS=n` those of the
System 21 / 22 games whose single translated file needs up to 4.5 GB (default 1). A game that fails is reported at the end
(`<game>/build-linux.log`) and the others are packaged anyway. The first run downloads appimagetool (1.9.0) into `~/.cache/namco-2x/`.

The packages end up in `~/n2x-linux-src/release/linux-VERSION/` (`OUT=...` to choose). Each binary's line says the newest glibc it
needs: 2.35 or lower runs on the Steam Deck.

## Publishing

On the GitHub page of the release: *Edit* > drag the files into *Attach binaries*. Or from the Ubuntu terminal, with the GitHub CLI
(`sudo apt install gh`, then `gh auth login` once):

```
gh release upload v0.11.0f2 ~/n2x-linux-src/release/linux-0.11.0f2/* --repo PantaRei1983/namco2x-decompile-custom
```

The AppImage names carry no version, so players update by overwriting the file and their Steam shortcuts keep working.

## The game launcher on Linux

The launcher of the Windows version (`launcher/`) is built and packaged too (`LAUNCHER=0` leaves it out):

- **.deb**: `namco-2x-launcher` (command and menu entry *Namco 2x Games Launcher*). It shows the installed games and starts them
  through `namco-2x-launch`, so they use the same data folders as their own menu entries.
- **AppImage / Steam Deck**: `GameLauncher-x86_64.AppImage`. It looks for the games' AppImages beside itself, then in the folder set in
  *Settings > Games folder*, `~/Applications` and `~/Downloads` (or pick one by hand with F3). On the Deck: put it in the same folder as
  the game AppImages and add only the launcher to Steam (*Add a Non-Steam Game*); it works in Game Mode with the controller.

Either way the ROM folder chosen in the launcher (F2) is handed to the games (`NAMCO2X_ROMS`): a game copies its zips from there into
its own `roms/` folder on the first start. The launcher's settings (`launcher.cfg`) and `launcher.log` are kept in
`~/.local/share/namco-2x-systems/` -- or in `namco-2x-systems-data/` beside the AppImages (portable mode), as the games do.

## The pieces

- `games.list` -- the games: their folders, CMake targets, names, ROM zips and how they are started. **A new game is one line here**
  (and its 256 x 256 icon in `pkg/icons/`); every script and the installed launcher read it.
- `pkg/build-stage.sh` -- builds the games and lays out the installed files (binaries, launcher, commands, menu entries, icons, README).
- `pkg/build-deb.sh` -- the `.deb` from that layout.
- `appimage/build-appimage.sh` -- one AppImage per game from that layout, and the game launcher's.
- `pkg/namco-2x-launch` -- the start script both use (the game launcher too): finds or asks for the ROM zips, picks the game's data folder (portable mode
  included) and starts the game.
- `pkg/icons/` -- the menu icons: a frame of each game's own title screen (`namco-2x-launcher.png`: the launcher's, from `launcher/res/launcher.ico`).
