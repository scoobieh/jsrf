#!/usr/bin/env python3
"""Fetch the pinned upstream reference. It is never compiled into the UWP app."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def git(*args, cwd=None):
    return subprocess.check_output(["git", *args], cwd=cwd, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dest", type=Path, default=ROOT / ".upstream/jsrf")
    args = parser.parse_args()
    if not shutil.which("git"):
        raise SystemExit("Git is required to fetch the reference repository.")
    lock = json.loads((ROOT / "upstream.lock.json").read_text())
    destination = args.dest.resolve()
    if destination.exists():
        if not (destination / ".git").exists():
            raise SystemExit(f"Destination exists but is not a Git repository: {destination}")
        head = git("rev-parse", "HEAD", cwd=destination)
        if head != lock["commit"]:
            raise SystemExit(f"Existing checkout is {head}, expected {lock['commit']}; refusing to overwrite it.")
        if git("status", "--porcelain", cwd=destination):
            raise SystemExit("Existing checkout has local modifications; refusing to treat it as the pinned reference.")
    else:
        destination.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "clone", lock["repository"], str(destination)], check=True)
        subprocess.run(["git", "checkout", "--detach", lock["commit"]], cwd=destination, check=True)
    head = git("rev-parse", "HEAD", cwd=destination)
    if head != lock["commit"]:
        raise SystemExit("Upstream commit verification failed.")
    print(f"Reference ready: {destination}\nPinned commit: {head}\nNo upstream code is linked into the UWP executable.")


if __name__ == "__main__":
    main()
