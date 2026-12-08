#!/bin/sh
# Cold-boot the real ROM in rt850, answer "MEMORY CLEAR O.K.? (Y/N)" with Y,
# and save the idle RUN-mode RAM image (build/booted.ram) used by the tests and
# research/tools/mathtest.py.
cd "$(dirname "$0")"
make -s rt850 || exit 1
mkdir -p ../../build
printf "boot 4000000\nscreen\nkey 07\nsave ../../build/booted.ram\nr 7900 5\n" | ./rt850 ../../roms
# Same state with a machine-code area 0100-1FFF reserved the way the monitor's
# USER1FFF command does it (bank 3 EFDCh: MEMINS + 7FFEh = 2000h).
printf "load ../../build/booted.ram\nbank 3\nreg hl 2000\nreg de 0100\ncall EFDC\nbank 1\nreg a 20\nreg bc 9000\nreg de 0000\ncall BFEE\nsave ../../build/user.ram\nr 7FFE 2\n" | ./rt850 ../../roms | tail -1
