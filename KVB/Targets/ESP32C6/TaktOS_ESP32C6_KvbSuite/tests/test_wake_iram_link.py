#!/usr/bin/env python3
"""Exercise C6 diagnostic placement with the RISC-V linker and HAL scripts."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET


def main():
	target = Path(__file__).resolve().parents[1]
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--iosonata-root", type=Path,
		default=target.parents[3].parent / "IOsonata")
	parser.add_argument("--toolchain-prefix", default="riscv-none-elf-")
	args = parser.parse_args()
	device = args.iosonata_root / "RISCV/Espressif/ESP32C/ldscript/gcc_esp32c6.ld"
	common = args.iosonata_root / "RISCV/ldscript"
	placement = target / "ioc/wake_iram.ld"
	symbols = target / "ioc/wake_iram_symbols.ld"
	checker = target / "ioc/check_wake_iram.py"
	assert device.is_file() and (common / "gcc_riscv_flash.ld").is_file()

	def run(tool, *items):
		return subprocess.run([args.toolchain_prefix + tool, *map(str, items)],
			text=True, capture_output=True)

	groups = {
		"kernel": ["TaktHalTrapDispatch", "TaktOSSemGiveSlowPath",
			"TaktQueueHandoffToReceiver", "TaktOSMutexUnlockSlowPath"],
		"kvb_port_taktos": ["kvb_sem_post"],
		"kvb_test_time": ["kvb_rt_sem_waiter_thread", "kvb_rt_queue_receiver_thread",
			"kvb_rt_mutex_waiter_thread"],
		"kvb_platform_riscv": ["kvb_platform_cycle_count"],
		"compiler": ["__clzsi2"],
	}
	with tempfile.TemporaryDirectory(prefix="kvb-c6-iram-") as temp:
		work = Path(temp)
		for group, names in groups.items():
			lines = []
			for name in names:
				section = ".text.cold" if "SlowPath" in name else ".text." + name
				lines += [f'.section {section},"ax"', f".global {name}",
					f".type {name},@function", f"{name}:", "ret", f".size {name},.-{name}"]
			(work / (group + ".S")).write_text("\n".join(lines) + "\n")
		startup = '''.section .reset,"ax"
.global ResetEntry
ResetEntry:
.option push
.option norelax
la gp, __global_pointer$
.option pop
la sp, __StackTop
tail ResetEntryInit
.section .text.ResetEntryInit,"ax"
.global ResetEntryInit
ResetEntryInit:
'''
		for reg, name in [("a0", "__iram_start__"), ("a1", "__iram_end__"),
			("a2", "__iram_data_start__"), ("a3", "__iram_loc__")]:
			startup += f"lui {reg},%hi({name})\naddi {reg},{reg},%lo({name})\n"
		# These are link fixtures, not executable startup or scheduler models.
		for names in groups.values():
			for name in names:
				startup += "call " + name + "\n"
		startup += '''ret
.section .iram.text.vectors,"ax"
.balign 256
.global RISCV_VectorTable
RISCV_VectorTable:
j TaktArchTrapEntry
.space 256
.section .iram.text.entry,"ax"
.global TaktArchTrapEntry
TaktArchTrapEntry:
ret
'''
		(work / "startup.S").write_text(startup)
		for source in work.glob("*.S"):
			r = run("as", "-march=rv32imac_zicsr", "-mabi=ilp32", source,
				"-o", source.with_suffix(".o"))
			assert r.returncode == 0, r.stderr
		for library, obj in [("libTaktOS_RV32.a", "kernel.o"), ("libgcc.a", "compiler.o")]:
			r = run("ar", "rcs", work / library, work / obj)
			assert r.returncode == 0, r.stderr
		for library in ["libc.a", "libstdc++.a"]:
			assert run("ar", "rcs", work / library).returncode == 0

		def link(scripts, output):
			# Put a reference-bearing object before -T, as a compiler driver can.
			options = ["-melf32lriscv", "--gc-sections", work / "startup.o",
				"-L", work, "-L", common]
			for script in scripts:
				options += ["-T", script]
			options += ["-o", output]
			options += [work / (name + ".o") for name in
				["kvb_port_taktos", "kvb_test_time", "kvb_platform_riscv"]]
			options += ["--start-group", work / "libTaktOS_RV32.a",
				work / "libgcc.a", "--end-group"]
			return run("ld", *options)

		old = work / "old_order.ld"
		old.write_text(placement.read_text() + "\n" + symbols.read_text())
		bad = work / "old_order.elf"
		r = link([old, device], bad)
		if r.returncode == 0:
			r = subprocess.run([sys.executable, str(checker), str(bad)],
				capture_output=True, text=True)
			print("Old script order:", "rejected by ELF check" if r.returncode else
				"not reproduced by this linker")
		else:
			print("Old script order: rejected by linker")

		good = work / "fixed.elf"
		r = link([placement, device, symbols], good)
		assert r.returncode == 0, r.stderr
		r = subprocess.run([sys.executable, str(checker), str(good),
			"--binary", str(work / "fixed.bin"), "--objcopy", args.toolchain_prefix + "objcopy"],
			capture_output=True, text=True)
		assert r.returncode == 0, r.stderr
		print(r.stdout.strip())

		# A stale flash image must not survive a failed ELF check.
		if bad.exists():
			(work / "bad.bin").write_bytes(b"stale image")
			r = subprocess.run([sys.executable, str(checker), str(bad),
				"--binary", str(work / "bad.bin"), "--objcopy", args.toolchain_prefix + "objcopy"],
				capture_output=True, text=True)
			if r.returncode:
				assert not (work / "bad.bin").exists()

	xml = ET.parse(target / "ioc/.cproject")
	configs = xml.findall("./storageModule/cconfiguration")
	diag = next(c for c in configs if c.attrib["id"].endswith(".wakeiram"))
	for option in diag.iter("option"):
		if option.attrib.get("superClass", "").endswith(".linker.scriptfile"):
			paths = [v.attrib["value"].strip('"') for v in option]
			assert len(paths) == 3
			assert paths[0] == "../wake_iram.ld" and paths[2] == "../wake_iram_symbols.ld"
			assert paths[1].endswith("/gcc_esp32c6.ld")
	configuration = diag.find("./storageModule/configuration")
	assert "check_wake_iram.py" in configuration.attrib["postbuildStep"]
	print("PASS: RV32 final copy symbols, flash image and managed script order")


if __name__ == "__main__":
	main()
