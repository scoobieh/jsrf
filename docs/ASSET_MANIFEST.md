# Asset manifest validation

This project can validate a user-supplied list of game files by relative path, byte size, and SHA-256. It does **not** load, parse, decrypt, or execute those files, and validation does not enable gameplay.

## Format

UTF-8 text, tab-separated. The first non-comment line must be:

```text
JSRF-ASSETS	1
```

Each entry is:

```text
relative/path	sizeBytes	sha256hex
```

Example:

```text
JSRF-ASSETS	1
# Paths are relative to LocalState/Game on Xbox, or the chosen root on PC.
media/track01.adx	123456	0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
a.bin	9	2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824
```

Rules:

- Forward slashes only; no absolute paths, drive letters, `.` segments, `..` segments, empty segments, or backslashes.
- Duplicate normalized paths are rejected.
- SHA-256 must be 64 hex characters; uppercase is normalized to lowercase.
- Comments start with `#`; blank lines are ignored.
- Limits: 1 MiB manifest, 100,000 entries, 1 GiB per checked asset.

## Generate a manifest on PC

From your own extracted game directory:

```bash
python3 tools/make_asset_manifest.py --root /path/to/game --output assets.manifest
```

The generator rejects symlinks and writes forward-slash relative paths. Keep the manifest outside the game root, or exclude it explicitly if it is inside.

## Validate on PC before uploading

```bash
python3 tools/run_asset_validator_tests.py   # synthetic self-test, optional
```

Build the validator with a C++17 compiler, then run:

```bash
asset_validator /path/to/game assets.manifest
```

Exit codes:

- `0`: every listed file matched.
- `1`: one or more files were missing, mismatched, unsafe, or unreadable.
- `2`: usage, root, or manifest error.

The PC validator rejects symlink components and paths that resolve outside the chosen root.

## Xbox UWP behavior

Place `assets.manifest` and the listed files under:

```text
LocalState\Game
```

Preserve relative paths. Press **A** to rescan. The app checks `base.xbe` identity first, then validates the optional manifest. The Assets screen reports matched, missing, mismatch, and error counts.

The UWP scanner uses app-local WinRT storage and the same portable path/manifest/hash code as the PC validator. It is still only a validation shell: no asset loader or game runtime is connected.
