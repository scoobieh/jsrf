# Validation record

Date: **2026-11-03**.

## Executed in the preparation environment

Environment: Debian Linux, Python 3.13, GCC 14.2.0. No MSVC, Windows SDK, UWP build tools, Xbox, or signing certificate was available.

| Check | Command | Result |
| --- | --- | --- |
| Portable core tests | `python3 tools/run_core_tests.py --sanitize` | **PASS — 116 core checks**, GCC with AddressSanitizer and UndefinedBehaviorSanitizer |
| Portable port-layer tests | included in `run_core_tests.py` | **PASS — 140 port checks**: SHA-256, safe paths, manifest parsing, frame clock, CRC32, save envelope |
| PC asset-validator tests | `python3 tools/run_asset_validator_tests.py` | **PASS — 9 checks**, including generated manifest, missing/mismatched files, traversal/duplicate/absolute-path rejection, and symlink escape |
| Static project/manifest/artwork checks | `python3 tools/validate_project.py` | **PASS — 36 project references, 6 manifest images, Xbox target, x64-only project** |
| XML parsing | `JsrfUwp.vcxproj`, `Package.appxmanifest` | **PASS** |
| GitHub Actions workflow YAML | `.github/workflows/windows-uwp.yml` | **PASS** parse check with PyYAML |
| Upstream snapshot audit | `python3 tools/audit_upstream.py <pinned-checkout> --output docs/upstream-audit.json` | **PASS — pinned commit and executable identity matched**; 2 game translation units, 7 known functions |
| Package artwork generation | `python3 tools/make_assets.py` | **PASS — six original PNG images generated** |

The portable tests validate only platform-independent C++ code. They do **not** validate WinRT, Direct3D, Direct2D, DirectWrite, package activation, or console behavior.

## Added but not executed here

- `scripts/Package-Uwp.ps1`: Windows-only MSBuild package/sign helper.
- `.github/workflows/windows-uwp.yml`: manual Windows CI workflow that attempts to install C++ UWP components, build an unsigned package, and upload it as an artifact.
- UWP `AssetScanner` extension for optional `assets.manifest` validation using the same portable path/SHA-256 code.

These Windows/UWP paths were prepared but **not run** in this Linux environment.

## Not executed / not claimed

- **MSBuild / UWP C++ compilation:** not run.
- **`.appx`/`.msix` package creation:** not run here; requires Windows.
- **Package signing:** not run. No certificate or private key is included.
- **Xbox deployment and hardware smoke tests:** not run.
- **Gameplay, audio, asset loading, original save format:** not implemented, therefore not tested.
- **Store certification / console compatibility guarantees:** not established.

## Required next validation on Windows

1. Install Visual Studio 2022 with Universal Windows Platform tools and C++ (v143) Universal Windows Platform tools, plus Windows 10 SDK 10.0.19041.0.
2. Run `scripts/Package-Uwp.ps1 -Configuration Release` or build/package from Visual Studio.
3. Sign the package with a development certificate whose publisher matches `CN=JSRF-Dev`, or use the Visual Studio packaging wizard.
4. Deploy to Xbox Developer Mode and complete the console smoke-test checklist in `BUILD_XBOX.md`.
5. Record any compiler/deployment/runtime fixes before treating the shell as console-validated.
