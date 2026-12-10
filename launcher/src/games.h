/* games.h -- THE LAUNCHER'S GAMES: every game this repository builds, as packaging/linux/games.list has them (folder, program, zips),
 * with the board, the genre and the cabinet for the launcher's categories and its details panel. A new game is one line here and
 * its logo in launcher/logos/<id>.png (none: its title is drawn instead). */
#ifndef LAUNCHER_GAMES_H
#define LAUNCHER_GAMES_H

enum { SYS21, SYS22, SUPER22, GORGON, SYS23, NSYS };
enum { G_RACING, G_SHOOTING, G_GUN, G_SPORTS, G_PARTY, NGENRE };
static const char *const sys_name[NSYS] = { "System 21", "System 22", "Super System 22", "Gorgon", "System 23" };
static const char *const genre_name[NGENRE] = { "Racing", "Shooting", "Light gun", "Sports", "Party" };

typedef struct {
    const char *id, *title;
    int year, sys;
    const char *board;          /* the exact board (the details panel) */
    int genre;
    const char *cab;            /* "Link play", "Single cabinet", "Three screens", "Twin cabinet" */
    const char *folder;         /* its folder in the source tree ("." = the top: Prop Cycle) */
    const char *build;          /* its build folder in there */
    const char *target;         /* the program it builds (Windows: .exe added) */
    const char *pkg;            /* its name on Windows (build-windows.sh's package, PantaRei1983's builds), NULL = the target's */
    const char *zips;           /* the MAME zips it needs, space separated; "a/b" = either one */
    const char *extra;          /* optional zips, copied when found */
    char style;                 /* how it starts: x = "PROGRAM extracted --window", w = "PROGRAM --window", p = Prop Cycle */
    const char *about;          /* one line for the details panel */
} game_t;

static const game_t games[] = {
    /* SYSTEM 21 */
    { "winrun",   "Winning Run", 1988, SYS21, "System 21", G_RACING, "Single cabinet", "winrun", "build-winrun", "WinningRun", NULL, "winrun.zip namcoc65.zip", "", 'x', "Formula One on Suzuka's track, Namco's first polygon racer." },
    { "winrungp", "Winning Run Suzuka Grand Prix", 1989, SYS21, "System 21", G_RACING, "Link play", "winrun", "build-winrungp", "WinningRunGP", NULL, "winrungp.zip namcoc65.zip", "", 'x', "The sequel: practice, qualifying and the race at Suzuka." },
    { "winrun91", "Winning Run '91", 1991, SYS21, "System 21", G_RACING, "Link play", "winrun", "build-winrun91", "WinningRun91", NULL, "winrun91.zip namcoc65.zip", "", 'x', "Two new courses and the 1991 cars." },
    { "driveyes", "Driver's Eyes", 1990, SYS21, "System 21", G_RACING, "Three screens", "driveyes", "build", "DriversEyes", NULL, "driveyes.zip namcoc68.zip", "", 'x', "A sports car on three screens: one screen, three monitors or one monitor split in three." },
    { "starblad", "Starblade", 1991, SYS21, "System 21", G_SHOOTING, "Single cabinet", "starblad", "build", "Starblade", NULL, "starblad.zip namcoc67.zip namcoc68.zip", "", 'x', "Fly the GeoSword against the enemy's fortress planet." },
    { "solvalou", "Solvalou", 1991, SYS21, "System 21", G_SHOOTING, "Single cabinet", "solvalou", "build", "Solvalou", NULL, "solvalou.zip namcoc67.zip namcoc68.zip", "", 'x', "Xevious in 3D: the Solvalou over the Nazca lines." },
    { "aircomb",  "Air Combat", 1992, SYS21, "System 21", G_SHOOTING, "Single cabinet", "aircomb", "build", "AirCombat", NULL, "aircomb.zip namcoc67.zip namcoc68.zip", "", 'x', "Jet fighter missions, the first of the series." },
    { "cybsled",  "Cyber Sled", 1993, SYS21, "System 21", G_SHOOTING, "Link play", "cybsled", "build", "cs21", "CyberSled", "cybsled.zip namcoc67.zip namcoc68.zip", "", 'x', "Hover tanks, one on one in an arena, steered with two levers." },
    /* SYSTEM 22 */
    { "ridgerac", "Ridge Racer", 1993, SYS22, "System 22", G_RACING, "Single cabinet", "ridgerac", "build", "rg", "RidgeRacer", "ridgerac.zip namcoc74.zip", "", 'x', "The one that started it: drift through Ridge City." },
    { "ridgera2", "Ridge Racer 2", 1994, SYS22, "System 22", G_RACING, "Link play", "ridgera2", "build", "r2", "RidgeRacer2", "ridgera2.zip namcoc74.zip", "", 'x', "Ridge Racer with up to eight linked cabinets." },
    { "acedrive", "Ace Driver", 1994, SYS22, "System 22", G_RACING, "Link play", "acedriver", "build", "ad", "AceDriver", "acedrive.zip namcoc74.zip", "", 'x', "Formula racing in a full cockpit cabinet." },
    { "cybrcomm", "Cyber Commando", 1994, SYS22, "System 22", G_SHOOTING, "Link play", "cybrcomm", "build", "cc", "CyberCommando", "cybrcomm.zip namcoc74.zip", "", 'x', "Walking mechs, one against one, on Cyber Sled's two levers." },
    { "raverace", "Rave Racer", 1995, SYS22, "System 22", G_RACING, "Link play", "raverace", "build", "rr", "RaveRacer", "raverace.zip namcoc74.zip", "", 'x', "The last System 22 Ridge Racer: mountain and city courses." },
    { "cybrcycc", "Cyber Cycles", 1995, SUPER22, "Super System 22", G_RACING, "Link play", "cybrcycc", "build", "cy", "CyberCycles", "cybrcycc.zip", "", 'x', "Superbikes in a Ridge Racer world." },
    { "victlap",  "Ace Driver: Victory Lap", 1996, SYS22, "System 22", G_RACING, "Link play", "victlap", "build", "VictoryLap", "AceDriverVictoryLap", "victlap.zip namcoc74.zip", "", 'x', "Ace Driver's sequel, new courses and cars." },
    /* SUPER SYSTEM 22 */
    { "airco22",  "Air Combat 22", 1995, SUPER22, "Super System 22", G_SHOOTING, "Single cabinet", "airco22", "build", "ac", "AirCombat22", "airco22b.zip", "", 'x', "Jet combat over sea and mountains, Arcade, Dogfight and more." },
    { "alpiner",  "Alpine Racer", 1995, SUPER22, "Super System 22", G_SPORTS, "Single cabinet", "alpiner", "build", "al", "AlpineRacer", "alpinerd.zip/alpinerc.zip/alpinerjc.zip", "", 'x', "Skiing on two foot plates: downhill and giant slalom." },
    { "dirtdash", "Dirt Dash", 1995, SUPER22, "Super System 22", G_RACING, "Single cabinet", "dirtdash", "build", "dd", "DirtDash", "dirtdash.zip", "dirtdasha.zip", 'x', "Off-road racing through jungle, canyon and snow." },
    { "timecris", "Time Crisis", 1995, SUPER22, "Super System 22", G_GUN, "Single cabinet", "timecris", "build", "tc", "TimeCrisis", "timecris.zip", "", 'x', "The pedal light-gun game: duck, reload, shoot." },
    { "alpinr2",  "Alpine Racer 2", 1996, SUPER22, "Super System 22", G_SPORTS, "Link play", "alpinr2", "build", "a2", "AlpineRacer2", "alpinr2b.zip/alpinr2a.zip", "", 'x', "More courses, slalom and linked racing." },
    { "alpines",  "Alpine Surfer", 1996, SUPER22, "Super System 22", G_SPORTS, "Single cabinet", "alpines", "build", "af", "AlpineSurfer", "alpines.zip", "", 'x', "Snowboarding: tricks and races down the mountain." },
    { "aquajet",  "Aqua Jet", 1996, SUPER22, "Super System 22", G_RACING, "Single cabinet", "aquajet", "build", "aj", "AquaJet", "aquajet.zip", "", 'x', "Jet-ski racing on rivers, canals and the sea." },
    { "propcycl", "Prop Cycle", 1996, SUPER22, "Super System 22", G_SPORTS, "Single cabinet", ".", "build", "propcycl", "PropCycle", "propcycl.zip", "", 'p', "Pedal a flying bicycle and pop the balloons." },
    { "tokyowar", "Tokyo Wars", 1996, SUPER22, "Super System 22", G_SHOOTING, "Link play", "tokyowar", "build", "tw", "TokyoWars", "tokyowar.zip", "", 'x', "Tank battles in the streets of Tokyo, team against team." },
    { "adillor",  "Armadillo Racing", 1997, SUPER22, "Super System 22", G_RACING, "Link play", "adillor", "build", "am", "ArmadilloRacing", "adillor.zip", "", 'x', "Roll an armadillo with the trackball." },
    /* GORGON */
    { "rapidrvr", "Rapid River", 1997, GORGON, "Gorgon (System 22.5)", G_SPORTS, "Single cabinet", "rapidrvr", "build", "rapidrvr", "RapidRiver", "rapidrvr.zip namco_asca1.zip", "", 'w', "Paddle a raft down the rapids." },
    { "finfurl",  "Final Furlong", 1997, GORGON, "Gorgon (System 22.5)", G_SPORTS, "Link play", "finfurl", "build", "finfurl", "FinalFurlong", "finfurl.zip namco_asca1.zip", "", 'w', "Ride a racehorse: push and pull the saddle." },
    /* SYSTEM 23 */
    { "timecrs2", "Time Crisis II", 1997, SYS23, "System 23", G_GUN, "Twin cabinet", "tc2", "build", "tc2", "TimeCrisis2", "timecrs2.zip", "namco_tssio.zip", 'w', "Two players side by side, two light guns." },
    { "motoxgo",  "Motocross Go!", 1997, SYS23, "System 23", G_RACING, "Single cabinet", "motoxgo", "build", "motoxgo", "MotocrossGo", "motoxgo.zip namco_asca3a.zip", "", 'w', "Motocross jumps on a bike cabinet." },
    { "downhill", "Downhill Bikers", 1997, SYS23, "System 23", G_RACING, "Link play", "downhill", "build", "downhill", "DownhillBikers", "downhill.zip namco_asca3.zip", "downhillu.zip", 'w', "Mountain bikes down the hill, up to four linked." },
    { "panicprk", "Panic Park", 1998, SYS23, "System 23", G_PARTY, "Single cabinet", "panicprk", "build", "panicprk", "PanicPark", "panicprk.zip namco_asca3a.zip", "", 'w', "Mini-games for two, with a mouse or a pad." },
    { "gunwars",  "Gunmen Wars", 1998, SYS23, "System 23 + GMEN", G_SHOOTING, "Link play", "gunwars", "build", "gunwars", "GunmenWars", "gunwars.zip namco_asca5.zip", "gunwarsj.zip gunwarsa.zip", 'w', "A first-person shooter for linked cabinets." },
    { "500gp",    "500 GP", 1998, SYS23, "Super System 23", G_RACING, "Single cabinet", "500gp", "build", "500gp", "500GP", "500gp.zip", "namco_fca10.zip", 'w', "Grand Prix motorcycles on a bike cabinet." },
    { "aking",    "Angler King", 1998, SYS23, "Super System 23", G_SPORTS, "Single cabinet", "aking", "build", "aking", "AnglerKing", "aking.zip", "namco_fca10.zip", 'w', "Cast, reel and land the big one." },
    { "crszone",  "Crisis Zone", 1999, SYS23, "System 23 Evolution 2", G_GUN, "Single cabinet", "crszone", "build", "crszone", "CrisisZone", "crszone.zip", "namco_csz1.zip", 'w', "Time Crisis with a machine gun and a shield." },
};
#define NGAMES ((int)(sizeof games / sizeof games[0]))
#endif
