#!/bin/bash
# Build the M55 context test. CMSIS points to CMSIS/Core/Include.
set -eu
cd "$(dirname "$0")"
R=../..
: "${CMSIS:?set CMSIS to CMSIS/Core/Include}"
OUT=${1:-test.elf}
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT
F="-mcpu=cortex-m55 -mthumb -mfloat-abi=hard -Os -g -ffunction-sections -fdata-sections -D__PROGRAM_START=__cmsis_start_unused -I$R/include -I$R/ARM/include -I$R/ARM/src -I$CMSIS ${CPPFLAGS:-}"
for s in "$R"/src/taktos*.cpp "$R"/ARM/src/TaktKernelCM.cpp main.cpp; do
 arm-none-eabi-g++ $F -fno-exceptions -fno-rtti -std=c++17 -c "$s" -o "$BUILD/$(basename "$s").o"
done
for s in startup.c vectors.S "$R/ARM/cm55/PendSV_M55.S"; do
 arm-none-eabi-gcc $F -c "$s" -o "$BUILD/$(basename "$s").o"
done
arm-none-eabi-gcc $F -nostdlib -T link.ld -Wl,--gc-sections "$BUILD"/*.o ${LDFLAGS:-} -Wl,--start-group -lc -lnosys -lgcc -Wl,--end-group -o "$OUT"
