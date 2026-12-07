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
		/* Keep the one-time tick setup and its callback in flash, as before. */
		EXCLUDE_FILE (*libTaktOS_RV32.a:*TaktKernelTick.o)
		*libTaktOS_RV32.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_port_taktos.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_test_time.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_platform_riscv.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		/* Select only the two C6 probe functions from the platform object.
		 * The static handler's C++ symbol is checked in the finished ELF. */
		*kvb_platform_esp32c6.o(
			.text.kvb_platform_irq_probe_trigger
			.text._ZL21kvb_esp32c6_probe_isrv
		)
		*libgcc.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		. = ALIGN(4);
	} > IRAM AT > FLASH
}
INSERT BEFORE .text;
