#!/bin/bash
# Builds the EFeru firmware for the PC with the simulated motors. The firmware (GPL-3.0) is not part of this repository:
# give the path of a copy of EFeru/hoverboard-firmware-hack-FOC. Usage: build.sh <firmware> <output> [extra -D flags]
set -e
fw=$1; out=$2; shift 2
here=$(cd "$(dirname "$0")" && pwd); model=$here/../../sim/model
o=$(mktemp -d); trap 'rm -rf "$o"' EXIT
inc="-I$here/stub -I$fw/Inc -I$model"
# ARM: char is unsigned, enums are short; the code relies on signed overflow wrapping like the Cortex-M3 does
# 32 bits, as on the board (the generated controller refuses other word sizes): needs g++-multilib
flags="-m32 -msse2 -mfpmath=sse -O2 -g -funsigned-char -fwrapv -DPLATFORMIO -D${VARIANT:-VARIANT_USART} $*"
for f in BLDC_controller BLDC_controller_data bldc; do gcc $flags $inc -w -c "$fw/Src/$f.c" -o "$o/$f.o"; done
for f in util main; do gcc $flags $inc -w -include "$here/stub/loops.h" -Dmain=eferu_main -c "$fw/Src/$f.c" -o "$o/$f.o"; done
g++ -std=c++17 $flags $inc -Wall -c "$here/harness.cpp" -o "$o/harness.o"
g++ -m32 -msse2 -mfpmath=sse -O2 -c "$model/plant.cpp" -o "$o/plant.o"
g++ -m32 "$o"/*.o -o "$out"
