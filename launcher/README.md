# Game launcher (v0.98.1)

One window for every game in this repository: pick a game, pick the folder that holds your MAME zips, play.

- **Categories**: all games, by board (System 21, System 22, Super System 22, Gorgon, System 23) and by genre
  (racing, shooting, light gun, sports, party). Each card shows the game's title logo (`logos/<id>.png`) and says
  "NOT BUILT" or "NO ROMS" when something is missing; the panel on the right says which zips and how to build it.
- **ROM folder**: F2, the Y button or *Settings*. When you play, the launcher puts the game's zips into the `roms/`
  beside its program (a hard link when it can, a copy otherwise), so the games themselves need no change.
  A game whose `extracted/` is already unpacked plays without the zips.
- **Updates**: at start (it can be turned off in *Settings*) it asks GitHub for the newest **release** of the public
  repository (`update_repo` in `launcher.cfg`, default `PantaRei1983/namco2x-decompile-custom`) -- the ready-built
  packages, not the commits -- and shows a banner when its tag (`v0.99` ...) is newer than this launcher's version
  (`LAUNCHER_VERSION` in `CMakeLists.txt`: set it to the release's number before building the release). Drafts and
  pre-releases are not counted. F5 / X opens the release's download page.
- **Driver's Eyes**: asks how to play it -- one screen, three monitors, or the three screens side by side on one monitor.
- Keys: arrows, Enter play, Tab category, F2 ROM folder, F3 locate the program, F5 news, F11 full screen, Esc back / quit.
  Pad: A play, B back, LB/RB category, Y ROM folder, X news, Start play, Back quit.

Where it looks for the programs: beside itself (the Windows names: `PropCycle.exe`, `WinningRun.exe`, `VictoryLap.exe` ...; the build targets `wrn`, `vl` ... too), then the
source tree (`<game>/build/<program>`, `winrun/build-winrun*/`), from its own folder and up to two folders above,
then the same in the **games folder** of *Settings* (`games_dir`). A program kept anywhere else: F3 or
*Locate the program...* picks it by hand (`program.<game>` in `launcher.cfg`). `launcher.log`, beside the
launcher, says where each game was found, or what it looked for.

## Build

    cmake -S launcher -B launcher/build && cmake --build launcher/build      # Linux: launcher/build/launcher

`build-windows.sh` builds `GameLauncher.exe` into `windows-release/` with `fonts/` and `logos/` beside it.
The settings live in `launcher.cfg` beside the program.

**Linux packages** (`packaging/linux/`): the `.deb` installs it as `namco-2x-launcher`, and `GameLauncher-x86_64.AppImage` is built
beside the games' AppImages. There it starts the installed games through `namco-2x-launch` (or the game AppImages found beside it),
hands them the ROM folder (`NAMCO2X_ROMS`), and keeps `launcher.cfg` in `~/.local/share/namco-2x-systems/` (the package folder is
read-only); see `packaging/linux/README.md`.
