/* QEMU virt target data for the production RV32 CLINT architecture. */
#include <stdint.h>
extern "C" {
extern const uintptr_t g_Rv32SoftIntAddr = 0x02000000u;
extern const uint32_t g_Rv32SoftIntSetValue = 1u;
extern const uint32_t g_Rv32SoftIntClearValue = 0u;
uint32_t g_Rv32TimerHz = 10000000u;
extern const uintptr_t g_Rv32MtimeAddr = 0x0200bff8u;
extern const uintptr_t g_Rv32MtimecmpAddr = 0x02004000u;
extern const uintptr_t g_Rv32MtimeControlAddr = 0u;
extern const uint32_t g_Rv32MtimeControlValue = 0u;
}
