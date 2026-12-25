# Porting plan and current boundaries

## Why the upstream build cannot simply be retargeted

The pinned upstream snapshot (`09ccc65`) contains two game translation units and seven known function symbols. `main_loop` still calls `FUN_000659c0`, `FUN_00145ca6`, and `FUN_00013a80` in the original executable. Its entry point resolves imports against the original Xbox kernel image at `0x80010000`, then transfers control to the original XBE entry point. The upstream CMake build creates an executable that `tools/patch.py` injects into a retail XBE.

That is a useful decompilation/patching workflow, but it is not a standalone game source tree. Changing the compiler target to x64 or UWP would not replace the missing game code, graphics, audio, input, file formats, or memory-layout assumptions.

The generated `docs/upstream-audit.json` records these observations. Fetch the reference with `python3 tools/fetch_upstream.py`; it is deliberately excluded from the UWP project.

## Architecture in this delivery

```text
CoreApplication / CoreWindow (UWP, x64)
        |
        +-- App lifetime, visibility, suspend/resume, frame loop
        +-- Windows.Gaming.Input -> portable InputMapper
        +-- WinRT app-local storage -> streaming executable identity check
        +-- Direct3D 11 swap chain + Direct2D/DirectWrite diagnostic UI
        +-- portable PortModel / AssetReport state
        |
        +-- [future] game simulation and asset subsystems
```

The current executable contains **no upstream XBE patch code** and makes no calls to fixed original-Xbox addresses. The renderer draws the port-foundation UI only.

## Subsystem work required

| Original Xbox dependency | UWP direction | Current state |
| --- | --- | --- |
| 32-bit x86 game code and fixed addresses | Continue decompilation; use portable types and explicit host interfaces | Not ported |
| Direct3D 8 / Xbox push buffers | Translate GPU commands and render states to D3D11/D3D12 | Diagnostic renderer only |
| Xbox audio APIs | XAudio2 or another UWP-compatible audio backend | Not implemented |
| Xbox controller/input APIs | `Windows.Gaming.Input`, user association, game-facing input state | Shell polling only |
| Xbox kernel, threads, synchronization | UWP-compatible primitives and service wrappers | Shell lifetime only |
| Disc/XBE file access and formats | WinRT storage plus format-specific loaders | Executable identity + optional manifest hash validation; no loaders |
| Original memory layout and allocations | Audit pointer widths, packing, alignment, address assumptions | Not ported |
| Save data | App-local storage with versioned migration and failure handling | Host-side save envelope primitive only; not the original save format |
| XBE entry/imports/patching | Remove from native port; use normal UWP activation | XBE path excluded |

## Milestones and acceptance criteria

### M0 — Reproducible shell build

- Build x64 Debug and Release with MSVC/UWP tools.
- Sign and deploy to an Xbox in Developer Mode.
- Complete the console checklist in `BUILD_XBOX.md`.
- Confirm package contents exclude game files and private keys.

### M1 — Data model and asset pipeline

- [x] Define a user-supplied asset manifest and safe relative-path policy.
- [x] Implement safe, asynchronous reads from app-local storage for identity/hash checks.
- [x] Provide a PC manifest generator/validator and synthetic failure tests.
- [ ] Identify and parse the first required archive/asset formats.
- [ ] Load one verified non-executable asset through a game-facing interface.
- Acceptance: a deterministic asset inventory and one verified non-executable asset load without original-Xbox pointers.

### M2 — First game subsystem

- Pick a small, observable subsystem from continued decompilation.
- Replace fixed-address calls with explicit interfaces.
- Add host-independent tests and a visible diagnostic harness.
- Acceptance: the subsystem runs in the UWP shell without the original executable.

### M3 — Rendering and audio translation

- Map a minimal original render path to the native backend.
- Implement texture/vertex formats, shaders, render states, and timing.
- Add audio voice/buffer management and input-to-game-state routing.
- Acceptance: a controlled original-game scene renders and responds to input, with no missing subsystem silently ignored.

### M4 — Playability and robustness

- Port remaining game logic, saves, streaming, and error paths.
- Validate controller/user association, suspend/resume, memory use, and performance on target consoles.
- Add regression tests against user-supplied reference captures.
- Acceptance: defined gameplay progression is reproducible on actual Xbox hardware.

## Guardrails

- Do not add the upstream CMake/XBE target to the UWP link step.
- Do not cast original addresses to native function pointers.
- Do not assume `sizeof(void*)`, structure packing, or endianness matches the original without checks.
- Do not treat an MD5 match as asset completeness or proof of ownership.
- Do not bundle or download commercial game assets.
- Do not claim a console build is tested until it has been compiled, deployed, and exercised on Windows/Xbox.

## Known shell limitations

- First connected gamepad only; no per-user assignment or multiplayer routing.
- No gameplay, audio, original save-format support, asset parser, or original render-state translation.
- Optional manifest validation checks only files the user lists; it does not discover or validate an entire disc automatically.
- Executable identification is capped at 64 MiB; manifest assets are capped at 1 GiB each and read in 64 KiB chunks.
- No Store certification, Xbox expanded-resource request, or hardware performance claim.
- The diagnostic UI is designed for landscape output; it is not a localized production front end.
