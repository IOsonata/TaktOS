#!/usr/bin/env python3
"""Check RV32 managed-project ISA/ABI options and library references."""
import argparse
from pathlib import Path
import re
import xml.etree.ElementTree as ET

ARCHS = ("clint", "clic", "intmtx")
VARIANTS = {
	"imc": ("false", "none"),
	"imac": ("true", "none"),
	"imafc": ("true", "single"),
	"imafdc": ("true", "double"),
}
PROFILES = ("Debug", "Release")
PREFIX = "ilg.gnumcueclipse.managedbuild.cross.riscv"


def CheckArchProject(root, arch, used_ids):
	path = root / "RISCV/rv32" / arch / "ioc/.cproject"
	tree = ET.parse(path).getroot()
	settings = tree.find("./storageModule[@moduleId='org.eclipse.cdt.core.settings']")
	configs = settings.findall("cconfiguration")
	expected = {f"{profile}_{variant}" for profile in PROFILES for variant in VARIANTS}
	names = set()
	scanner = tree.find("./storageModule[@moduleId='scannerConfiguration']")
	scanner_ids = {e.get("instanceId") for e in scanner.findall("scannerConfigBuildInfo")}
	expected_scanners = set()
	for entry in configs:
		config = entry.find("./storageModule[@moduleId='cdtBuildSystem']/configuration")
		name = config.get("name")
		assert name not in names, (path, name)
		names.add(name)
		profile, variant = name.split("_")
		atomic, fp = VARIANTS[variant]
		assert profile in PROFILES
		options = {o.get("superClass"): o.get("value") for o in config.findall(".//option")}
		assert options[PREFIX + ".option.target.isa.atomic"] == atomic
		assert options[PREFIX + ".option.target.isa.compressed"] == "true"
		assert options[PREFIX + ".option.target.isa.multiply"] == "true"
		assert options[PREFIX + ".option.target.isa.extensions"] == "zicsr"
		assert options[PREFIX + ".option.target.isa.fp"] == PREFIX + ".option.isa.fp." + fp
		assert options[PREFIX + ".option.target.abi.integer"] == PREFIX + ".option.abi.integer.ilp32"
		assert options[PREFIX + ".option.target.abi.fp"] == PREFIX + ".option.abi.fp." + fp
		assert config.find(".//builder").get("buildPath").endswith("/" + name)
		assert any(e.get("name") == f"/TaktOS_RV32_{arch.upper()}/{name}"
			for e in entry.findall(".//entry") if e.get("kind") == "libraryPath")
		assert config.get("id") == entry.get("id")
		assert entry.find("./storageModule[@moduleId='org.eclipse.cdt.core.settings']").get("id") == entry.get("id")
		ids = {e.get("id") for e in entry.iter() if (e.get("id") or "").startswith(PREFIX)}
		assert used_ids.isdisjoint(ids), (path, name, used_ids & ids)
		used_ids.update(ids)
		folder = config.find("folderInfo")
		for tool in folder.findall("./toolChain/tool"):
			if arch == "intmtx" and tool.get("superClass", "").endswith((".assembler", ".c.compiler", ".cpp.compiler")):
				defs = [e.get("value") for o in tool.findall("option")
					if o.get("superClass", "").endswith(".defs") for e in o.findall("listOptionValue")]
				assert "TAKT_RV32_INTMTX" in defs, (path, name, tool.get("name"))
			if tool.get("superClass", "").endswith((".c.compiler", ".cpp.compiler")):
				inp = tool.find("inputType")
				expected_scanners.add(";".join([config.get("id"), folder.get("id"), tool.get("id"), inp.get("id")]))
	assert names == expected, (path, names, expected)
	assert scanner_ids == expected_scanners, path
	return len(configs)


def CheckConsumers(root):
	n = 0
	pattern = re.compile(r"/RISCV/rv32/(clint|clic|intmtx)/ioc/([^/\x22]+)\x22?$")
	for path in root.rglob(".cproject"):
		if path.parent.parent.parent.name in ARCHS and "RISCV/rv32/" in str(path):
			continue
		text = path.read_text()
		if "RISCV/rv32/" not in text:
			continue
		for config in ET.fromstring(text).findall(".//configuration"):
			values = [e.get("value", "") for e in config.findall(".//listOptionValue")]
			refs = [v for v in values if "/RISCV/rv32/" in v and "/ioc/" in v]
			for ref in refs:
				match = pattern.search(ref)
				assert match, (path, ref)
				arch, name = match.groups()
				profile, variant = name.split("_")
				assert profile == config.get("name").split("_")[0], (path, ref, config.get("name"))
				assert variant in VARIANTS, (path, ref)
				assert "TaktOS_RV32_" + arch.upper() in values, (path, ref)
				n += 1
	return n


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--iosonata-root", type=Path, help="Optional sibling IOsonata checkout")
	args = parser.parse_args()
	root = Path(__file__).resolve().parents[1]
	ids = set()
	total = sum(CheckArchProject(root, arch, ids) for arch in ARCHS)
	refs = CheckConsumers(root)
	if args.iosonata_root:
		refs += CheckConsumers(args.iosonata_root)
	print(f"PASS: {total} RV32 configurations, {refs} library references")


if __name__ == "__main__":
	main()
