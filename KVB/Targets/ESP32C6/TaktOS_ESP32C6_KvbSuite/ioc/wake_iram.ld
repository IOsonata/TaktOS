/* Application-only diagnostic, passed before IOsonata's normal C6 script.
 * Select the wake code before the common .text wildcard consumes it.
 * Include the existing IRAM code in one contiguous startup copy, with the
 * HAL vector table first. Memory regions and startup remain HAL-owned.
 */
SECTIONS
{
	.kvb.wake.iram : ALIGN(256)
	{
		KEEP(*(.iram.text.vectors))
		. = ALIGN(4);
		KEEP(*(.iram.text))
		*(.iram.text.*)
		*libTaktOS_RV32.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_port_taktos.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_test_time.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_platform_riscv.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*libgcc.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		. = ALIGN(4);
	} > IRAM AT > FLASH
}
INSERT BEFORE .text;
