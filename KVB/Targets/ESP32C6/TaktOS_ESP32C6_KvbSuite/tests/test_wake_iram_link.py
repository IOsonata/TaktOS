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
		"kernel": ["TaktOSSemGiveSlowPath",
			"TaktQueueHandoffToReceiver", "TaktOSMutexUnlockSlowPath"],
		"TaktKernelTick": ["TaktOSTickInit", "TaktArchTickHandler"],
		"kvb_port_taktos": ["kvb_sem_post"],
		"kvb_test_time": ["kvb_rt_sem_waiter_thread", "kvb_rt_queue_receiver_thread",
			"kvb_rt_mutex_waiter_thread"],
		"kvb_platform_riscv": ["kvb_platform_cycle_count"],
		"kvb_platform_esp32c6": ["kvb_platform_irq_probe_trigger",
			"_ZL21kvb_esp32c6_probe_isrv", "kvb_platform_irq_probe_init"],
		"compiler": ["__clzsi2"],
	}
	with tempfile.TemporaryDirectory(prefix="kvb-c6-iram-") as temp:
		work = Path(temp)
		for group, names in groups.items():
			lines = []
			for name in names:
				section = ".text.cold" if "SlowPath" in name else ".text." + name
				binding = ".local" if name == "_ZL21kvb_esp32c6_probe_isrv" else ".global"
				lines += [f'.section {section},"ax"', f"{binding} {name}",
					f".type {name},@function", f"{name}:"]
				if name == "kvb_platform_irq_probe_init":
					lines += ["call _ZL21kvb_esp32c6_probe_isrv"]
				lines += ["ret", f".size {name},.-{name}"]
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
				if name != "_ZL21kvb_esp32c6_probe_isrv":
					startup += "call " + name + "\n"
		startup += '''ret
.section .iram.text.vectors,"ax"
.balign 256
.global RISCV_VectorTable
RISCV_VectorTable:
j MSIP_IRQHandler
j SYSTIMER_IRQHandler
.space 256
.section .iram.text.entry,"ax"
.global MSIP_IRQHandler
MSIP_IRQHandler:
ret
.global SYSTIMER_IRQHandler
SYSTIMER_IRQHandler:
ret
.section .iram.text,"ax"
.global RISCV_TrapHandler
RISCV_TrapHandler:
ret
'''
		(work / "startup.S").write_text(startup)
		for source in work.glob("*.S"):
			r = run("as", "-march=rv32imac_zicsr", "-mabi=ilp32", source,
				"-o", source.with_suffix(".o"))
			assert r.returncode == 0, r.stderr
		for library, obj in [("libTaktOS_RV32_INTMTX.a", "kernel.o"),
			("libTaktOS_RV32_INTMTX.a", "TaktKernelTick.o"), ("libgcc.a", "compiler.o")]:
			r = run("ar", "rcs", work / library, work / obj)
			assert r.returncode == 0, r.stderr
		for library in ["libc.a", "libstdc++.a"]:
			assert run("ar", "rcs", work / library).returncode == 0

		def link(scripts, output):
			# Put a reference-bearing object before -T, as a compiler driver can.
			options = ["-melf32lriscv", "--gc-sections", work / "startup.o",
				"-L", work, "-L", common, "-L", device.parent]
			for script in scripts:
				options += ["-T", script]
			options += ["-o", output]
			options += [work / (name + ".o") for name in
				["kvb_port_taktos", "kvb_test_time", "kvb_platform_riscv", "kvb_platform_esp32c6"]]
			options += ["--start-group", work / "libTaktOS_RV32_INTMTX.a",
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
		r = link([placement, device.name, symbols], good)
		assert r.returncode == 0, r.stderr
		r = subprocess.run([sys.executable, str(checker), str(good),
			"--binary", str(work / "fixed.bin"), "--objcopy", args.toolchain_prefix + "objcopy"],
			capture_output=True, text=True)
		assert r.returncode == 0, r.stderr
		print(r.stdout.strip())
		r = run("nm", "-n", good)
		assert r.returncode == 0, r.stderr
		addresses = {fields[2]: int(fields[0], 16) for line in r.stdout.splitlines()
			if len(fields := line.split()) == 3}
		for name in ("kvb_platform_irq_probe_init",):
			assert 0x42000000 <= addresses[name] < 0x42400000, name
		assert 0x40808000 <= addresses["TaktOSTickInit"] < 0x40810000

		# Each probe selector must be effective; a successful link alone is insufficient.
		for name in ("kvb_platform_irq_probe_trigger", "_ZL21kvb_esp32c6_probe_isrv"):
			missed = work / "missed_probe.ld"
			selector = "\t\t\t.text." + name + "\n"
			assert selector in placement.read_text()
			missed.write_text(placement.read_text().replace(selector, ""))
			missed_elf = work / "missed_probe.elf"
			r = link([missed, device, symbols], missed_elf)
			assert r.returncode == 0, r.stderr
			r = subprocess.run([sys.executable, str(checker), str(missed_elf)],
				capture_output=True, text=True)
			assert r.returncode != 0 and "outside the copied RAM code" in r.stderr, r.stderr
		print("PASS: both probe functions checked in RAM; platform init remains in flash, architecture tick in RAM")

		# A stale flash image must not survive a failed ELF check.
		if bad.exists():
			(work / "bad.bin").write_bytes(b"stale image")
			r = subprocess.run([sys.executable, str(checker), str(bad),
				"--binary", str(work / "bad.bin"), "--objcopy", args.toolchain_prefix + "objcopy"],
				capture_output=True, text=True)
			if r.returncode:
				assert not (work / "bad.bin").exists()

	xml = ET.parse(target / "ioc/.cproject")
	configs = xml.findall("./storageModule/cconfiguration/storageModule/configuration")
	assert {"Debug", "Release", "Release_WakeIRAM"} <= {c.get("name") for c in configs}
	sibling = target.parents[3].parent / "IOsonata"
	for config in configs:
		name = config.get("name")
		expected = [device.name]
		if name == "Release_WakeIRAM":
			expected = ["../wake_iram.ld", device.name, "../wake_iram_symbols.ld"]
			assert "check_wake_iram.py" in config.attrib["postbuildStep"]
		for lang in ("c", "cpp"):
			tool = next(t for t in config.iter("tool")
				if t.get("superClass", "").endswith("." + lang + ".linker"))
			options = {o.get("superClass").split(".")[-1]:
				[v.get("value").strip('"') for v in o] for o in tool.findall("option")}
			assert options["scriptfile"] == expected, (name, lang)
			# A stale installed script must not override the sibling HAL archive.
			for directory in (device.parent, common):
				relative = directory.relative_to(args.iosonata_root)
				paths = [p for p in options["paths"] if p.endswith("/" + relative.as_posix())]
				assert paths, (name, lang, relative)
				first = (target / "ioc" / name / paths[0]).resolve()
				assert first == (sibling / relative).resolve(), (name, lang, paths)
				assert any(p.startswith("${system_property:") for p in paths[1:]), (name, lang, paths)
	print("PASS: RV32 copy symbols, flash image, managed script order and IOsonata search paths")


if __name__ == "__main__":
	main()
