#!/usr/bin/env python3
"""Generate a JSRF-ASSETS manifest from a user-supplied directory. No game files are bundled."""
import argparse
import fnmatch
import hashlib
from pathlib import Path
import sys

CHUNK = 1024 * 1024


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        while True:
            chunk = handle.read(CHUNK)
            if not chunk:
                break
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--exclude", action="append", default=[], help="Glob relative to root; may be repeated")
    parser.add_argument("--max-file-mib", type=int, default=1024)
    args = parser.parse_args()
    root = args.root.resolve()
    output = args.output.resolve()
    if not root.is_dir():
        print(f"Root is not a directory: {root}", file=sys.stderr)
        return 2
    entries = []
    for path in sorted(root.rglob("*")):
        if path.is_symlink():
            print(f"Symlink rejected: {path}", file=sys.stderr)
            return 2
        if not path.is_file():
            continue
        resolved = path.resolve()
        if resolved == output:
            continue
        relative = resolved.relative_to(root).as_posix()
        if any(fnmatch.fnmatch(relative, pattern) for pattern in args.exclude):
            continue
        size = resolved.stat().st_size
        if size > args.max_file_mib * 1024 * 1024:
            print(f"File exceeds limit: {relative}", file=sys.stderr)
            return 2
        entries.append((relative, size, sha256(resolved)))
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write("JSRF-ASSETS\t1\n")
        for relative, size, digest in entries:
            handle.write(f"{relative}\t{size}\t{digest}\n")
    print(f"Wrote {len(entries)} entries to {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
