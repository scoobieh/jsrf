#!/usr/bin/env python3
"""Compile and run portable core/port tests; does not build or test the UWP app."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
CORE_SOURCES = [SRC / "Core/Md5.cpp", SRC / "Core/PortModel.cpp"]
PORT_SOURCES = [
    SRC / "Core/Sha256.cpp", SRC / "Core/PathSafety.cpp", SRC / "Core/AssetManifest.cpp",
    SRC / "Core/FrameClock.cpp", SRC / "Core/Crc32.cpp", SRC / "Core/SaveContainer.cpp",
]


def build_and_run(name: str, test_source: Path, sources: list[Path], sanitize: bool):
    with tempfile.TemporaryDirectory(prefix=f"jsrf-{name}-") as tmp:
        if os.name == "nt" and shutil.which("cl"):
            output = Path(tmp) / f"{name}.exe"
            command = ["cl", "/nologo", "/std:c++17", "/W4", "/WX", "/EHsc", "/I" + str(SRC),
                       str(test_source), *map(str, sources), "/Fe:" + str(output)]
            subprocess.run(command, cwd=tmp, check=True)
        else:
            compiler = shutil.which("g++") or shutil.which("clang++")
            if not compiler:
                raise SystemExit("Need g++, clang++, or MSVC cl.exe in a Developer Command Prompt.")
            output = Path(tmp) / name
            command = [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic",
                       "-I" + str(SRC), str(test_source), *map(str, sources), "-o", str(output)]
            if sanitize:
                command += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-g"]
            subprocess.run(command, check=True)
        subprocess.run([str(output)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", action="store_true", help="Enable ASan/UBSan with GCC or Clang")
    args = parser.parse_args()
    build_and_run("core_tests", ROOT / "tests/core_tests.cpp", CORE_SOURCES, args.sanitize)
    build_and_run("port_tests", ROOT / "tests/port_tests.cpp", PORT_SOURCES, args.sanitize)


if __name__ == "__main__":
    main()
