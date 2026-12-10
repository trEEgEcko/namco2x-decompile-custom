# aircomb/tools/game.sh -- sourced by the other tools: this game's names (the shared steps: ../../tools/gen/s21_tools.sh)
GAME=aircomb                                   # the folder, the program images aircomb_master.bin / aircomb_slave.bin
PFX=ac                                         # the Ghidra projects acm (master), acs (slave); p-code acm.pcode / acs.pcode
ZIPS=aircomb.zip,namcoc67.zip,namcoc68.zip
PM=ac2-mpr-u.3j,ac2-mpr-l.1j                 # the master 68000's ROM_LOAD16_BYTE pair (u = even bytes)
PS=ac2-spr-u.6c,ac2-spr-l.4c                 # the slave's
EXE=airc                                        # the program: build/airc (Windows: airc.exe)
cpu_names() { case $1 in m) bin=${GAME}_master.bin; p=${PFX}m; base=cm ;; s) bin=${GAME}_slave.bin; p=${PFX}s; base=cs ;; esac; }
