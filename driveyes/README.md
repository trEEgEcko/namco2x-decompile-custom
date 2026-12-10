# Driver's Eyes (Namco System 21, 1990)

The cabinet has **three screens**, each driven by its own board: the centre one and the two sides. Here each board is one copy of
the program, and the three copies are linked over the cabinet LAN (`engine/link_host.c`, `src/link/s21_lanlink.c`). From LuKa-86's
fork (LuKa-86/namco22-arcade-lan), on this repository's menu.

## Build

    ./build.sh /path/to/driveyes.zip /path/to/namcoc68.zip      (first time; later just ./build.sh)

The first time, the two 68000 programs are translated with Ghidra: set `N22TOOLS` to the folder with `ghidra_12.1.4_PUBLIC` and
`work/` (as for the other System 21 games, `tools/import.sh`).

## Play

| How | Start |
| --- | --- |
| One screen only (the centre board) | `build/driv extracted --window` (Windows: `build\driv.exe`) |
| Three monitors on one PC | `Play on three monitors.bat` (Linux: `./play3.sh monitors`) |
| One monitor, split in three | `Play on one monitor.bat` (Linux: `./play3.sh one`) |
| Three PCs, one screen each | each PC: `link.cfg` with `link = on`, `cabinets = 3` and its own `cabinet =` (1 the centre, 2 the left, 3 the right), then start the game as usual |

On one PC the three copies share their settings (a change in one copy's menu reaches the others) and close together. The centre
copy has the sound and the controls. With three PCs the cabinet number alone says which screen a copy is (`--screen left|centre|right`
still overrides it). The Cabinet page of the Esc menu has the screen joins (a black bar where two screens meet, for the
one-monitor layout) and the link lights.
