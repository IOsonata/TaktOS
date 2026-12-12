#!/usr/bin/env python3
"""Check the final C6 RAM diagnostic ELF before creating its flash image."""

import argparse
from pathlib import Path
import struct
import subprocess
import sys


def check_elf(path):
	data = Path(path).read_bytes()
	if data[:6] != b"\x7fELF\x01\x01":
		raise ValueError("expected a little-endian ELF32 executable")
	header = struct.unpack_from("<16sHHIIIIIHHHHHH", data)
	if header[1] != 2 or header[2] != 243:
		raise ValueError("expected a RISC-V executable")
	if header[9] != 32 or header[11] != 40 or not header[12]:
		raise ValueError("unsupported ELF header layout")

	sections = [struct.unpack_from("<10I", data, header[6] + i * 40)
		for i in range(header[12])]

	def contents(section):
		start, size = section[4], section[5]
		if start + size > len(data):
			raise ValueError("section extends beyond the ELF file")
		return data[start:start + size]

	def name_at(strings, offset):
		end = strings.find(b"\0", offset)
		if offset >= len(strings) or end < 0:
			raise ValueError("invalid ELF string offset")
		return strings[offset:end].decode("ascii")

	names = contents(sections[header[13]])
	by_name = {name_at(names, s[0]): s for s in sections}
	symbols = {}
	local_functions = {}
	for section in sections:
		if section[1] != 2:
			continue
		if section[9] != 16 or section[5] % 16:
			raise ValueError("invalid symbol table")
		strings = contents(sections[section[6]])
		for offset in range(0, section[5], 16):
			symbol = struct.unpack_from("<IIIBBH", contents(section), offset)
			if not symbol[5]:
				continue
			name = name_at(strings, symbol[0])
			if symbol[3] >> 4 in (1, 2):
				symbols[name] = symbol[1]
			elif symbol[3] & 15 == 2:
				local_functions.setdefault(name, []).append(symbol[1])

	code = by_name[".kvb.wake.iram"]
	start, size = code[3], code[5]
	end = start + size
	if code[1] != 1 or code[2] & 6 != 6:
		raise ValueError("RAM diagnostic section must contain allocated executable bytes")
	if start != 0x40808000 or not size or end > 0x40810000 or size % 4:
		raise ValueError("RAM diagnostic section is outside the C6 IRAM allocation")
	loads = []
	for i in range(header[10]):
		segment = struct.unpack_from("<8I", data, header[5] + i * 32)
		if segment[0] == 1:
			loads.append(segment)
	matches = [p for p in loads if p[1] <= code[4] and
		code[4] + size <= p[1] + p[4] and p[2] + code[4] - p[1] == start]
	if len(matches) != 1:
		raise ValueError("RAM diagnostic section has no unique flash load segment")
	load = matches[0][3] + code[4] - matches[0][1]
	if not 0x42000000 <= load < load + size <= 0x42400000:
		raise ValueError("RAM copy source is outside flash")

	expected = {
		"__iram_start__": start,
		"__iram_end__": end,
		"__iram_data_start__": start,
		"__iram_loc__": load,
		"__iram_size__": size,
		"RISCV_VectorTable": start,
		"ResetEntry": 0x42000008,
	}
	for name, value in expected.items():
		actual = symbols.get(name)
		if actual != value:
			shown = "missing" if actual is None else f"0x{actual:08x}"
			raise ValueError(f"{name}: got {shown}, expected 0x{value:08x}")
	if header[4] != expected["ResetEntry"]:
		raise ValueError("incorrect ELF reset entry")
	if not 0x42000000 <= symbols["ResetEntryInit"] < 0x42400000:
		raise ValueError("startup copy routine must execute from flash")
	if by_name.get(".iram.text", (0, 0, 0, 0, 0, 0))[5]:
		raise ValueError("IRAM input exists outside the startup copy")
	for name in ("MSIP_IRQHandler", "SYSTIMER_IRQHandler", "TaktArchTickHandler",
		"TaktOSSemGiveSlowPath",
		"TaktQueueHandoffToReceiver", "TaktOSMutexUnlockSlowPath", "kvb_sem_post",
		"kvb_platform_cycle_count", "RISCV_TrapHandler", "kvb_platform_irq_probe_trigger"):
		if not start <= symbols[name] < end:
			raise ValueError(f"{name} is outside the copied RAM code")
	if len({symbols[name] for name in ("MSIP_IRQHandler", "SYSTIMER_IRQHandler", "RISCV_TrapHandler")}) != 3:
		raise ValueError("software, timer and peripheral interrupts must have distinct entries")
	probe = local_functions.get("_ZL21kvb_esp32c6_probe_isrv", [])
	if len(probe) != 1 or not start <= probe[0] < end:
		raise ValueError("kvb_esp32c6_probe_isr is missing, ambiguous or outside the copied RAM code")
	boot = by_name[".dboot_hdr"]
	magic = struct.pack("<II", 0xAEDB041D, 0xAEDB041D)
	if boot[3] != 0x42000000 or contents(boot) != magic:
		raise ValueError("incorrect C6 direct-boot header")
	return start, load, contents(code), magic


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("elf", type=Path)
	parser.add_argument("--binary", type=Path, help="create this .bin only after validation")
	parser.add_argument("--objcopy", default="riscv-none-elf-objcopy")
	args = parser.parse_args()
	try:
		if args.binary:
			if args.binary.suffix != ".bin" or args.binary.resolve() == args.elf.resolve():
				raise ValueError("binary output must be a separate .bin file")
			args.binary.unlink(missing_ok=True)
		start, load, payload, magic = check_elf(args.elf)
		if args.binary:
			subprocess.run([args.objcopy, "-O", "binary", str(args.elf), str(args.binary)],
				check=True)
			image = args.binary.read_bytes()
			offset = load - 0x42000000
			if image[:8] != magic or image[offset:offset + len(payload)] != payload:
				raise ValueError("binary does not contain the checked boot header and RAM image")
		print(f"Wake IRAM check: PASS ({len(payload)} bytes, "
			f"flash 0x{load:08x} -> RAM 0x{start:08x}; IRQ probe in RAM)")
	except (OSError, ValueError, KeyError, IndexError, struct.error,
		subprocess.CalledProcessError) as error:
		if args.binary and args.binary.suffix == ".bin" and args.binary.resolve() != args.elf.resolve():
			args.binary.unlink(missing_ok=True)
		print(f"Wake IRAM check: FAIL: {error}", file=sys.stderr)
		return 1
	return 0


if __name__ == "__main__":
	sys.exit(main())
