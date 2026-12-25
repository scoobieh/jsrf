# JSRF → Xbox UWP port foundation

**Status: source project prepared, not a playable game.**

This is a native **x64 Universal Windows Platform** foundation for an eventual port of [dplewis/jsrf](https://github.com/dplewis/jsrf), targeting **Xbox Developer Mode**. It is based on the upstream snapshot pinned in `upstream.lock.json` (`09ccc65`).

The upstream project is an early original-Xbox decompilation whose build output patches an existing `.xbe`. It does not contain enough standalone game logic to produce a playable UWP game. This project therefore does **not** link the upstream XBE patch, original executable, or game assets.

## What is included

- A Visual Studio 2022 UWP solution (`JsrfUwp.sln`), x64 Debug/Release.
- An Xbox-targeted package manifest, with Desktop also enabled for local shell debugging.
- A native Direct3D 11 + Direct2D/DirectWrite diagnostic shell.
- Controller polling, radial stick deadzones, button-edge handling, and keyboard shortcuts.
- A nonblocking, app-local `Game/base.xbe` identity checker using the upstream US-release MD5.
- Optional SHA-256 asset-manifest validation on Xbox and a PC-side validator/generator.
- Portable timing, CRC32, and save-envelope primitives for later port work.
- Original geometric package artwork; no game artwork or media.
- Portable C++17 core/port tests, asset-validator tests, project validation tools, and an upstream audit.
- Windows packaging script and optional GitHub Actions Windows workflow.
- Build, deployment, asset-manifest, and porting documentation.

## What is not included

- No playable JSRF game loop, levels, rendering translation, audio, saves, or asset loaders.
- No original Xbox executable, disc image, or game assets.
- No signed `.appx`/`.msix` package. Windows/UWP compilation and Xbox deployment must be performed on a Windows development PC.
- No claim of console certification or hardware validation.

See **[VALIDATION.md](VALIDATION.md)** for exactly what was checked.

## Quick start

1. Read **[BUILD_XBOX.md](BUILD_XBOX.md)** and install the C++ UWP tooling.
2. Open `JsrfUwp.sln` in Visual Studio 2022.
3. Select **x64** and **Debug** or **Release**.
4. Create/select a development signing certificate and configure the Xbox as a remote machine.
5. Deploy with **F5**. The expected result is the **JSRF / XBOX UWP — Port foundation** screen, not gameplay.

For a Windows command-line package build:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\scripts\Package-Uwp.ps1 -Configuration Release
```

That script produces an **unsigned** `.appx`/`.msix` by default. It is **not installable until signed and trusted**. To sign with a certificate already in a Windows certificate store:

```powershell
.\scripts\Package-Uwp.ps1 -Configuration Release -CertificateThumbprint <thumbprint>
```

Visual Studio's remote deployment/package wizard remains the recommended first path. A manual GitHub Actions workflow is included at `.github/workflows/windows-uwp.yml`; it builds an unsigned Windows artifact and does not deploy to a console.

## Controls

| Input | Action |
| --- | --- |
| A / Enter / Space | Rescan `LocalState\Game\base.xbe` |
| X / View / D-pad right or down / Tab | Next screen |
| B / D-pad left or up / Shift+Tab / Left / Esc | Previous screen |
| Y / Menu / D | Toggle technical details |

The Input screen displays the first connected gamepad. It does not yet associate controllers with users or drive a player.

## Optional executable identity check

The app creates `LocalState\Game` on first launch. You may supply `base.xbe` from your own **US** copy of the game through Xbox Device Portal. The checker compares its MD5 with the upstream reference:

```text
f4e366bfdceee551a09f42219c90d84e
```

This is an identification aid, **not** a security check, proof of ownership, complete asset validation, or a game loader. A matching file still will not make the game playable. Folder pickers are not used because they are unsupported on Xbox [10](https://learn.microsoft.com/en-us/uwp/extension-sdks/uwp-limitations-on-xbox).

You can also place `assets.manifest` in `LocalState\Game` to validate listed files by relative path, size, and SHA-256. See **[docs/ASSET_MANIFEST.md](docs/ASSET_MANIFEST.md)**. This still does not load or run game content.

## Source layout

```text
JsrfUwp.sln / JsrfUwp.vcxproj   Visual Studio UWP project
Package.appxmanifest           Xbox + Desktop device families
src/App.*                      CoreApplication lifetime and main loop
src/Core/                      Portable state, input, hashes, manifest, timing, save envelope
src/Platform/                  WinRT storage, input host, D3D11/D2D renderer
Assets/                        Original package images
tests/                         Portable core and port tests
tools/                         Tests, PC asset validator/generator, audit, reference fetch
scripts/Build-Uwp.ps1           Windows compile helper
scripts/Package-Uwp.ps1         Windows UWP package/sign helper
docs/ASSET_MANIFEST.md          Asset manifest format and validation
docs/upstream-audit.json        Generated upstream snapshot audit
.github/workflows/windows-uwp.yml  Optional Windows CI package build
BUILD_XBOX.md                   Windows/Xbox setup and deployment
PORTING.md                      Work required for an actual game port
THIRD_PARTY_NOTICES.md          Upstream/source notice
```

## Tests and reference source

On Windows (Developer Command Prompt), Linux, or macOS with a C++17 compiler:

```bash
python3 tools/run_core_tests.py
# GCC/Clang only:
python3 tools/run_core_tests.py --sanitize
python3 tools/run_asset_validator_tests.py
python3 tools/validate_project.py
```

Generate and validate an asset manifest from your own files:

```bash
python3 tools/make_asset_manifest.py --root /path/to/game --output assets.manifest
# After building tools/pc_asset_validator.cpp:
asset_validator /path/to/game assets.manifest
```

To fetch the pinned upstream repository for study (not part of the UWP build):

```bash
python3 tools/fetch_upstream.py
python3 tools/audit_upstream.py .upstream/jsrf
```

Regenerating package artwork requires Pillow, but the generated PNG files are already included:

```bash
python3 tools/make_assets.py
```

## Next engineering step

Start with the subsystem boundaries and acceptance criteria in **[PORTING.md](PORTING.md)**. The immediate goal is a reproducible Windows/UWP build and console smoke test of this shell; gameplay requires substantial additional decompilation and replacement of original Xbox subsystems.
