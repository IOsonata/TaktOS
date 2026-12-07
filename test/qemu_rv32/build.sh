#!/bin/bash
# GNU bare-metal RV32 compiler; NEWLIB_INCLUDE supplies libc declarations only.
set -eu
cd "$(dirname "$0")"
R=../..
: "${NEWLIB_INCLUDE:?set NEWLIB_INCLUDE to the newlib headers directory}"
OUT=${1:-test.elf}
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT
CC=${CROSS_COMPILE:-riscv64-unknown-elf-}gcc
CXX=${CROSS_COMPILE:-riscv64-unknown-elf-}g++
AR=${CROSS_COMPILE:-riscv64-unknown-elf-}ar
F="-march=${RISCV_ARCH:-rv32imac_zicsr} -mabi=${RISCV_ABI:-ilp32} -mcmodel=medany -Os -g -ffreestanding -ffunction-sections -fdata-sections -I$R/include -I$R/RISCV/include -I$R/RISCV/rv32/include -isystem $NEWLIB_INCLUDE ${CPPFLAGS:-}"
for s in "$R"/src/taktos*.cpp "$R"/RISCV/rv32/src/TaktKernelRiscv.cpp "$R"/RISCV/rv32/clint/src/TaktKernelTick.cpp "$R"/src/posix/{mqueue,errno,clock}.cpp; do
 "$CXX" $F -fno-exceptions -fno-rtti -std=gnu++23 -c "$s" -o "$BUILD/$(basename "$s").o"
done
"$CC" $F -c "$R/RISCV/rv32/src/ctx_switch.S" -o "$BUILD/ctx.o"
"$AR" rcs "$BUILD/libTaktOS.a" "$BUILD"/*.o
"$CXX" $F -fno-exceptions -fno-rtti -std=gnu++23 -c main.cpp -o "$BUILD/main.o"
"$CXX" $F -fno-exceptions -fno-rtti -std=gnu++23 -c target.cpp -o "$BUILD/target.o"
for s in startup.S fp_context.S irq.c runtime.c; do "$CC" $F -fno-builtin -c "$s" -o "$BUILD/$s.o"; done
"$CC" $F -nostdlib -T link.ld -Wl,--gc-sections "$BUILD/main.o" "$BUILD/target.o" "$BUILD/startup.S.o" "$BUILD/fp_context.S.o" "$BUILD/irq.c.o" "$BUILD/runtime.c.o" "$BUILD/libTaktOS.a" -lgcc -o "$OUT"

# The architecture has a mandatory target-data contract. A build without
# the provider must fail at link time, not select a default MMIO map.
if [ "${CHECK_TARGET_LINK:-0}" = 1 ]; then
 if "$CC" $F -nostdlib -T link.ld -Wl,--gc-sections "$BUILD/main.o" "$BUILD/startup.S.o" "$BUILD/fp_context.S.o" "$BUILD/irq.c.o" "$BUILD/runtime.c.o" "$BUILD/libTaktOS.a" -lgcc -o "$BUILD/missing-target.elf" >"$BUILD/missing-target.log" 2>&1; then
  echo "FAIL: RV32 linked without target data" >&2
  exit 1
 fi
 grep -q 'g_Rv32SoftIntAddr' "$BUILD/missing-target.log"
 echo "Required target data link check: PASS"
fi
