# starblad/tools/game.sh -- sourced by the other tools: this game's names (the shared steps: ../../tools/gen/s21_tools.sh)
GAME=starblad                                   # the folder, the program images starblad_master.bin / starblad_slave.bin
PFX=sb                                         # the Ghidra projects sbm (master), sbs (slave); p-code sbm.pcode / sbs.pcode
ZIPS=starblad.zip,namcoc67.zip,namcoc68.zip
PM=st2_mpu.mpru,st2_mpl.mprl                 # the master 68000's ROM_LOAD16_BYTE pair (u = even bytes)
PS=st1-sp-u.bin,st1-sp-l.bin                 # the slave's
EXE=star                                        # the program: build/star (Windows: star.exe)
cpu_names() { case $1 in m) bin=${GAME}_master.bin; p=${PFX}m; base=cm ;; s) bin=${GAME}_slave.bin; p=${PFX}s; base=cs ;; esac; }
