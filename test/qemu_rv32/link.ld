OUTPUT_ARCH(riscv)
ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 16M }
SECTIONS {
 .text : { KEEP(*(.init)) KEEP(*(.vectors)) *(.text*) *(.iram.text*) *(.rodata*) } > RAM
 .data : { __global_pointer$ = . + 0x800; *(.data*) *(.sdata*) } > RAM
 .bss : { *(.bss*) *(.sbss*) *(COMMON) } > RAM
 _stack_top = ORIGIN(RAM) + LENGTH(RAM);
}
