#!/bin/bash
# GNU bare-metal RV32 compiler; NEWLIB_INCLUDE supplies libc declarations only.
set -eu
cd "$(dirname "$0")"
R=../..
: "${IOSONATA:?set IOSONATA to the IOsonata source root}"
: "${NEWLIB_INCLUDE:?set NEWLIB_INCLUDE to the newlib headers directory}"
OUT=${1:-test.elf}
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT
CC=${CROSS_COMPILE:-riscv64-unknown-elf-}gcc
CXX=${CROSS_COMPILE:-riscv64-unknown-elf-}g++
AR=${CROSS_COMPILE:-riscv64-unknown-elf-}ar
F="-march=rv32imac_zicsr -mabi=ilp32 -mcmodel=medany -Os -g -ffreestanding -ffunction-sections -fdata-sections -I$R/include -I$R/RISCV/include -I$R/RISCV/rv32/include -isystem $NEWLIB_INCLUDE"
for s in "$R"/src/taktos*.cpp "$R"/RISCV/rv32/src/TaktKernelRiscv.cpp "$R"/src/posix/{mqueue,errno,clock}.cpp; do
 "$CXX" $F -fno-exceptions -fno-rtti -std=c++17 -c "$s" -o "$BUILD/$(basename "$s").o"
done
"$CC" $F -c "$R/RISCV/rv32/src/ctx_switch.S" -o "$BUILD/ctx.o"
"$AR" rcs "$BUILD/libTaktOS.a" "$BUILD"/*.o
"$CXX" $F -fno-exceptions -fno-rtti -std=c++17 -c main.cpp -o "$BUILD/main.o"
for s in startup.S irq.c runtime.c; do "$CC" $F -I"$IOSONATA/RISCV/include" -fno-builtin -c "$s" -o "$BUILD/$s.o"; done
"$CC" $F -nostdlib -T link.ld -Wl,--gc-sections "$BUILD/main.o" "$BUILD/startup.S.o" "$BUILD/irq.c.o" "$BUILD/runtime.c.o" "$BUILD/libTaktOS.a" -lgcc -o "$OUT"
