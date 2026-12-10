Namco 2x Systems (namco2x-decompile-custom): @GAMES@
-- decompiled engines for the Namco System 21 / 22 / 23 arcade games
https://github.com/PantaRei1983/namco2x-decompile-custom  (a fork of https://github.com/spacestate1/namco22-decompile)
=============================================================================================================================

WHERE THE ROMS GO
-----------------
This package contains NO game data. You need the MAME ROM sets (the zips, not unzipped), in YOUR home folder:

@ROMS@

"a.zip or b.zip": either one (a set and its clone). Optional zips are used when they are there.

Easiest way: start the game once (from the applications menu, or the AppImage). It creates its folder, tells you what is missing
and opens the folder; copy the zip(s) in and start it again. Zips already in ~/Downloads are picked up automatically.
(~/.local is a hidden folder: in a file manager press Ctrl+H to see it.)

The first start unpacks the zips into the game folder (extracted/); after that the zips may be removed. Settings, high scores and
recordings are kept in the same folder. Folders from an older namco22 install (~/.local/share/namco22/) are used as they are.

STEAM DECK: download the AppImage of each game, put the ROM zips next to it (or in the folders above), then in Desktop Mode
right-click the AppImage > Add to Steam (or Steam > Add a Non-Steam Game) and start it from Game Mode. The AppImages use the Deck's
own SDL2, so Steam Input works; the menu opens with R3 or Esc.

THE GAME LAUNCHER: every game on one screen. The .deb installs it as "Namco 2x Games Launcher" (command: namco-2x-launcher); for
the AppImages, put GameLauncher-x86_64.AppImage in the same folder as the game AppImages and start that one (on the Deck, add only
the launcher to Steam). Choose your ROM folder in it with F2: each game copies its zips from there on its first start.

APPIMAGES: zips placed next to the .AppImage file (or in a roms/ folder beside
it) are found too. PORTABLE MODE: make a folder named namco-2x-systems-data next
to the AppImages (an older namco22-data folder works too), and each game keeps
everything in it, in <game>/, instead of ~/.local/share/namco-2x-systems -- one disk then works on a Steam Deck and another PC.
The AppImage standard's portable folder works as well: a folder named after the
AppImage plus .home (TimeCrisis-x86_64.AppImage.home or TimeCrisis-x86_64.home).
The AppImage names have no version number: to update, overwrite the file.

PLAYING
-------
Every game: 5 coin, 1 / Enter start, Esc the menu (Display, Audio, Controls: every key and pad button can be changed there),
F12 picture. A number after the command is the window's size (`panicpark 2`), --fullscreen starts fullscreen, and
--set KEY=VALUE changes a setting for one run (`timecrisis2 --set widescreen=1`). The keys of each game are in Esc > Controls
and in the fork's README on GitHub.
Custom crosshair: PNG files (8-bit, up to 256 x 256) in a crosshairs/ folder beside the program (Windows) or in the game's
             ~/.local/share/namco-2x-systems/<game>/ folder (Linux); pick one in Esc -> Display -> Crosshair image.
A game controller works too (Esc -> Controls to rebind).
