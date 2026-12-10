"""s21_prepare.py GAMEDIR ZIPS MASTER_U,MASTER_L SLAVE_U,SLAVE_L [ZIP PATHS...]

A System 21 game's ROM folder and its two 68000 program images for Ghidra and the lifter:
  GAMEDIR/extracted/   every file of the MAME zips ZIPS (comma separated, e.g. starblad.zip,namcoc67.zip,namcoc68.zip), when a chip is
                       missing there; the zips are taken from the paths given, else looked for in GAMEDIR, GAMEDIR/roms, the top folder,
                       its roms/ and ~/Downloads (the game itself also unpacks them on its first start: src/host/cs21_roms.c)
  GAMEDIR/<game>_master.bin, <game>_slave.bin   the ROM_LOAD16_BYTE pairs interleaved (the u chip the even byte)"""
import os, sys, zipfile

gd, zips, pm, ps = sys.argv[1], sys.argv[2].split(','), sys.argv[3].split(','), sys.argv[4].split(',')
given = sys.argv[5:]
game = os.path.basename(os.path.abspath(gd))
ex = os.path.join(gd, 'extracted')
os.makedirs(ex, exist_ok=True)
if not all(os.path.exists(os.path.join(ex, c)) for c in pm + ps):
    top = os.path.dirname(os.path.abspath(gd))
    where = [gd, os.path.join(gd, 'roms'), top, os.path.join(top, 'roms'), os.path.expanduser('~/Downloads')]
    for z in zips:
        p = next((g for g in given if os.path.basename(g).lower() == z.lower()), None)
        p = p or next((os.path.join(w, z) for w in where if os.path.isfile(os.path.join(w, z))), None)
        if not p:
            sys.exit('*** %s not found: give its path (./build.sh /path/to/%s ...) or put it in %s/roms' % (z, z, game))
        with zipfile.ZipFile(p) as f:
            for n in f.namelist():
                if not n.endswith('/'):
                    open(os.path.join(ex, os.path.basename(n)), 'wb').write(f.read(n))
        print('ROMs from', p)
def pair(u, l):
    a = open(os.path.join(ex, u), 'rb').read(); b = open(os.path.join(ex, l), 'rb').read()
    return bytes(v for p in zip(a, b) for v in p)
master = bytearray(pair(*pm))
if game == 'solvalou' and master[0x20CE4:0x20CEC] == bytes.fromhex('33FC000100200128'):
    # MAME init_solvalou: the master's `move.w #1,($200128).l` at 0x20CE4 writes 0 -- with 1 the 3D picture is drawn a few times
    # after the POST and then never again (the polygons stand still). Patched HERE, before Ghidra, so the lifted code has it
    master[0x20CE6:0x20CE8] = b'\x00\x00'
open(os.path.join(gd, game + '_master.bin'), 'wb').write(bytes(master))
open(os.path.join(gd, game + '_slave.bin'), 'wb').write(pair(*ps))
