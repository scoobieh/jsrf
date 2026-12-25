#!/usr/bin/env python3
"""Compile and exercise the PC asset validator with synthetic files only."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCES = [
    ROOT / "tools/pc_asset_validator.cpp",
    ROOT / "src/Core/AssetManifest.cpp",
    ROOT / "src/Core/PathSafety.cpp",
    ROOT / "src/Core/Sha256.cpp",
]
checks = 0


def check(condition, message):
    global checks
    checks += 1
    if not condition:
        raise SystemExit("FAIL: " + message)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def manifest(entries):
    return "JSRF-ASSETS\t1\n" + "".join(f"{p}\t{len(d)}\t{sha(d)}\n" for p, d in entries)


def compile_validator(directory: Path) -> Path:
    if os.name == "nt" and shutil.which("cl"):
        output = directory / "asset_validator.exe"
        command = ["cl", "/nologo", "/std:c++17", "/W4", "/WX", "/EHsc", "/I" + str(ROOT / "src"),
                   *map(str, SOURCES), "/Fe:" + str(output)]
        subprocess.run(command, cwd=directory, check=True)
    else:
        compiler = shutil.which("g++") or shutil.which("clang++")
        if not compiler:
            raise SystemExit("Need g++, clang++, or MSVC cl.exe in a Developer Command Prompt.")
        output = directory / "asset_validator"
        command = [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic",
                   "-I" + str(ROOT / "src"), *map(str, SOURCES), "-o", str(output)]
        subprocess.run(command, check=True)
    return output


def run(validator: Path, root: Path, manifest_path: Path):
    result = subprocess.run([str(validator), str(root), str(manifest_path)], capture_output=True, text=True)
    try:
        report = json.loads(result.stdout) if result.stdout.strip() else None
    except json.JSONDecodeError:
        report = None
    return result.returncode, report, result.stderr


def main():
    with tempfile.TemporaryDirectory(prefix="jsrf-assets-") as tmp:
        tmp = Path(tmp)
        validator = compile_validator(tmp)
        root = tmp / "game"
        root.mkdir()
        (root / "media").mkdir()
        a = b"hello jsrf"
        b = bytes(range(256)) * 4
        (root / "a.bin").write_bytes(a)
        (root / "media/b.bin").write_bytes(b)
        good = tmp / "good.manifest"
        good.write_text(manifest([("a.bin", a), ("media/b.bin", b)]), encoding="utf-8")
        code, report, _ = run(validator, root, good)
        check(code == 0 and report["summary"]["ok"] == 2, "valid assets should pass")

        generated = tmp / "generated.manifest"
        subprocess.run([sys.executable, str(ROOT / "tools/make_asset_manifest.py"),
                        "--root", str(root), "--output", str(generated)], check=True)
        code, report, _ = run(validator, root, generated)
        check(code == 0 and report["summary"]["ok"] == 2, "generated manifest should validate")

        missing = tmp / "missing.manifest"
        missing.write_text(manifest([("a.bin", a), ("missing.bin", b"missing")]), encoding="utf-8")
        code, report, _ = run(validator, root, missing)
        check(code == 1 and report["summary"]["missing"] == 1, "missing asset should fail")

        (root / "a.bin").write_bytes(b"tampered")
        code, report, _ = run(validator, root, good)
        check(code == 1 and report["summary"]["mismatch"] == 1, "changed asset should mismatch")
        (root / "a.bin").write_bytes(a)

        bad_size = tmp / "bad-size.manifest"
        bad_size.write_text(f"JSRF-ASSETS\t1\na.bin\t{len(a)+1}\t{sha(a)}\n", encoding="utf-8")
        code, report, _ = run(validator, root, bad_size)
        check(code == 1 and report["summary"]["mismatch"] == 1, "size mismatch should fail")

        traversal = tmp / "traversal.manifest"
        traversal.write_text(f"JSRF-ASSETS\t1\n../escape\t0\t{sha(b'')}\n", encoding="utf-8")
        code, _, _ = run(validator, root, traversal)
        check(code == 2, "traversal manifest should be rejected")

        duplicate = tmp / "duplicate.manifest"
        duplicate.write_text(manifest([("a.bin", a), ("a.bin", a)]), encoding="utf-8")
        code, _, _ = run(validator, root, duplicate)
        check(code == 2, "duplicate manifest should be rejected")

        absolute = tmp / "absolute.manifest"
        absolute.write_text(f"JSRF-ASSETS\t1\n/absolute\t0\t{sha(b'')}\n", encoding="utf-8")
        code, _, _ = run(validator, root, absolute)
        check(code == 2, "absolute manifest path should be rejected")

        outside = tmp / "outside.bin"
        outside.write_bytes(b"outside")
        link = root / "link.bin"
        symlink_supported = True
        try:
            link.symlink_to(outside)
        except (OSError, NotImplementedError):
            symlink_supported = False
        if symlink_supported:
            escape = tmp / "escape.manifest"
            escape.write_text(manifest([("link.bin", b"outside")]), encoding="utf-8")
            code, report, _ = run(validator, root, escape)
            check(code == 1 and report["summary"]["unsafe"] == 1, "symlink escape should be rejected")
        else:
            print("SKIP: symlink creation unavailable")

        print(f"PASS: {checks} asset-validator checks")


if __name__ == "__main__":
    main()
