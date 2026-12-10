"""s21_callret.py PCODE IMAGE -- the calls (jsr / bsr) in DumpPcode's p-code whose return point is no instruction, one address a line (hex).

Ghidra takes a callee for one that never returns when its analysis of it says so; in a FRESH project that happens to calls that do
return (Starblade's master: every jsr 0x40068 and a few after it), and the game stops there with "jump to an address that is no known
instruction". Their return points are seeds (tools/gen/s21_tools.sh, s21_import_all)."""
import re, sys

pcode, image = sys.argv[1], sys.argv[2]
size = len(open(image, 'rb').read())
ins, cov = {}, set()
for m in re.finditer(r'^I ([0-9a-f]+) (\d+) \S+ (.*)$', open(pcode).read(), re.M):
    a, n = int(m.group(1), 16), int(m.group(2))
    ins[a] = (n, m.group(3)); cov.update(range(a, a + n))
for a, (n, t) in sorted(ins.items()):
    if t.startswith(('jsr', 'bsr')):
        r = a + n
        if r not in cov and r + 2 <= size:
            print('%X' % r)
