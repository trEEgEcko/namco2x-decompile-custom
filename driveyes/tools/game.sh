# driveyes/tools/game.sh -- sourced by the other tools: this game's names (the shared steps: ../../tools/gen/s21_tools.sh)
GAME=driveyes                                   # the folder, the program images driveyes_master.bin / driveyes_slave.bin
PFX=de                                         # the Ghidra projects dem (master), des (slave); p-code dem.pcode / des.pcode
ZIPS=driveyes.zip,namcoc68.zip
PM=de2-mp-ub.3j,de2-mp-lb.1j                 # the master 68000's ROM_LOAD16_BYTE pair (u = even bytes)
PS=de1-sp-ub.6c,de1-sp-lb.4c                 # the slave's
EXE=driv                                        # the program: build/driv (Windows: driv.exe)
cpu_names() { case $1 in m) bin=${GAME}_master.bin; p=${PFX}m; base=cm ;; s) bin=${GAME}_slave.bin; p=${PFX}s; base=cs ;; esac; }
