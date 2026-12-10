"""bins.py ROMDIR SET OUTDIR -- the set's three 68000 program images for Ghidra and the lifter (master.bin, slave.bin, gpu.bin), from
its ROM_LOAD16_BYTE pairs (the u chip the even byte).

Suzuka GP and '91: the GPU waits for a word in its RAM to change BETWEEN two reads in a row (move.w (a),D0 ; cmp.w (a),D0 ; beq back to
the move) -- the change only comes from an interrupt that lands between the two reads, and a lifted CPU takes interrupts between
loop passes only, so it would wait for ever. MAME patches the same loop (init_winrungp / init_winrun91: on the board a slightly
different GPU clock lets it through): read once, then wait until it differs. The same patch goes into the image here."""
import os, sys
romdir, s, out = sys.argv[1], sys.argv[2], sys.argv[3]
N = {'winrun': (('wr2-mpub.3k', 'wr2-mplb.1k'), ('wr1-spu.6b', 'wr1-spl.4b'), ('wr1-gp0u.1k', 'wr1-gp0l.3k', 'wr1-gp1u.1l', 'wr1-gp1l.3l')),
     'winrungp': (('sg1-mp-ub.3k', 'sg1-mp-lb.1k'), ('sg1-sp-u.6b', 'sg1-sp-l.4b'), ('sg1-gp0-u.1j', 'sg1-gp0-l.3j', 'sg1-gp1-u.1l', 'sg1-gp1-l.3l')),
     'winrun91': (('r911-mpu.3k', 'r911-mpl.1k'), ('r911-spu.6b', 'r911-spl.4b'), ('r911-gp0u.1j', 'r911-gp0l.3j', 'r911-gp1u.1l', 'r911-gp1l.3l'))}[s]
def pairs(names):
    b = bytearray()
    for i in range(0, len(names), 2):
        u = open(os.path.join(romdir, names[i]), 'rb').read(); l = open(os.path.join(romdir, names[i + 1]), 'rb').read()
        b += bytes(v for p in zip(u, l) for v in p)
    return b
os.makedirs(out, exist_ok=True)
gpu = pairs(N[2])
if s == 'winrungp':                                          # 6018 move.w ; 601E cmp.w ; 6024 beq 6018 -> beq 601E
    assert gpu[0x6024:0x6026] == b'\x67\xf2'; gpu[0x6024:0x6026] = b'\x67\xf8'
elif s == 'winrun91':                                        # 1916 clr.w (watchdog) ; 191C move.w ; 1922 cmp.w ; 1928 beq 1916
    assert gpu[0x1928:0x192A] == b'\x67\xec'
    gpu[0x1916:0x1922] = gpu[0x191C:0x1922] + gpu[0x1916:0x191C]   # move first, then the watchdog clear in the loop
    gpu[0x1928:0x192A] = b'\x67\xf2'                                # beq 191C
for name, b in (('master.bin', pairs(N[0])), ('slave.bin', pairs(N[1])), ('gpu.bin', gpu)):
    open(os.path.join(out, name), 'wb').write(b)
print('images for', s, 'in', out)
