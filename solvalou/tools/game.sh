# solvalou/tools/game.sh -- sourced by the other tools: this game's names (the shared steps: ../../tools/gen/s21_tools.sh)
GAME=solvalou                                   # the folder, the program images solvalou_master.bin / solvalou_slave.bin
PFX=sv                                         # the Ghidra projects svm (master), svs (slave); p-code svm.pcode / svs.pcode
ZIPS=solvalou.zip,namcoc67.zip,namcoc68.zip
PM=sv1-mp-u.bin,sv1-mp-l.bin                 # the master 68000's ROM_LOAD16_BYTE pair (u = even bytes)
PS=sv1-sp-u.bin,sv1-sp-l.bin                 # the slave's
EXE=sol                                        # the program: build/sol (Windows: sol.exe)
cpu_names() { case $1 in m) bin=${GAME}_master.bin; p=${PFX}m; base=cm ;; s) bin=${GAME}_slave.bin; p=${PFX}s; base=cs ;; esac; }
