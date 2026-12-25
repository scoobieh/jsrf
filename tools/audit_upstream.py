#!/usr/bin/env python3
"""Inspect the pinned decompilation without compiling or executing game code."""
import argparse
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repository", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    repo = args.repository.resolve()
    lock = json.loads((ROOT / "upstream.lock.json").read_text())
    head = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=repo, text=True).strip()
    if head != lock["commit"]:
        raise SystemExit(f"Expected pinned commit {lock['commit']}, found {head}")
    dirty = subprocess.check_output(["git", "status", "--porcelain"], cwd=repo, text=True).strip()
    if dirty:
        raise SystemExit("Upstream checkout has local modifications; use a clean pinned checkout for the audit.")
    kb = json.loads((repo / "kb.json").read_text(encoding="utf-8"))
    if kb["md5"] != lock["executable_md5"]:
        raise SystemExit("Upstream executable identity differs from the lock file.")
    objects = kb["objects"]
    main_source = (repo / "src/jsrf/main/main.c").read_text(encoding="utf-8")
    report = {
        "commit": head,
        "game_translation_units": len(objects),
        "known_functions": sum(len(obj.get("functions", [])) for obj in objects),
        "known_data_symbols": sum(len(obj.get("data", [])) for obj in objects),
        "function_symbols": [
            {"name": function["decl"], "address": function["addr"], "source": obj.get("source", obj["name"])}
            for obj in objects for function in obj.get("functions", [])
        ],
        "fixed_address_calls_in_main_loop": sorted(set(re.findall(r"FUN_[0-9a-fA-F]+", main_source))),
        "original_xbox_kernel_image_base_present": "0x80010000" in (repo / "src/entrypoint.c").read_text(encoding="utf-8"),
        "upstream_output": "Patched original-Xbox XBE, not a native UWP executable",
        "executable_md5_for_identification_only": kb["md5"],
        "top_level_license_files": sorted(p.name for p in repo.iterdir() if p.is_file() and p.name.lower().startswith(("license", "copying"))),
        "game_assets_inspected": False,
    }
    text = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(text, encoding="utf-8")
    print(text, end="")


if __name__ == "__main__":
    main()
