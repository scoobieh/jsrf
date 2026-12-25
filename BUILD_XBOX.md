# Build and deploy to Xbox Developer Mode

> This produces the **port-foundation shell**, not a playable JSRF game. These steps have not been executed on a Windows PC or Xbox in this delivery.

## 1. Development PC

Use a Windows PC with **Visual Studio 2022 (17.x)** and these components:

- **Universal Windows Platform development** workload.
- **C++ Universal Windows Platform tools** (not installed by default in the UWP workload).
- **Desktop development with C++**, MSVC **v143** x64 tools.
- **Windows 10 SDK 10.0.19041.0**, matching `WindowsTargetPlatformVersion` in the project.

The project minimum is `10.0.16299.0`. If you use a different installed SDK, retarget the project and update `MaxVersionTested` in `Package.appxmanifest` consistently. Do not raise the minimum version unless you have tested that OS version on the console. Microsoft's setup guide describes the C++ UWP workload and x64 remote configuration ([setup guide](https://learn.microsoft.com/en-us/previous-versions/windows/uwp/xbox-apps/development-environment-setup)).

Enable Developer Mode on the Windows PC if Visual Studio requests it.

## 2. Xbox console

1. Activate **Xbox Developer Mode** using Microsoft's Dev Mode activation flow.
2. Switch to Developer Mode and sign in with a user on the console.
3. Put the PC and console on the same trusted local network.
4. Open **Dev Home** and note the console IP/hostname and Visual Studio pairing PIN.

Retail Mode does not accept this sideloaded development deployment; use Developer Mode for testing [2](https://learn.microsoft.com/en-us/windows/uwp/xbox-apps/frequently-asked-questions). The manifest explicitly includes `Windows.Xbox`, as required for an Xbox device-family package [5](https://learn.microsoft.com/en-us/uwp/schemas/appxpackage/uapmanifestschema/element-f-targetdevicefamily).

## 3. Open and configure the solution

1. Open `JsrfUwp.sln`.
2. Set the solution platform to **x64**. There are intentionally no x86/ARM configurations.
3. Set the startup project to **JsrfUwp**.
4. In project **Properties → Debugging**:
   - Debugger to launch: **Remote Machine**.
   - Machine name: the Xbox IP/hostname.
   - Authentication: **Universal (Unencrypted Protocol)**.
5. In **Properties → Packaging**, choose **Choose Certificate → Create test certificate** (or select an existing trusted development certificate). The certificate publisher must match the manifest publisher, currently `CN=JSRF-Dev`.

No `.pfx` or private key is included. Do not commit one. Universal authentication is intended for trusted development networks, not untrusted networks ([deployment guidance](https://learn.microsoft.com/th-th/windows/uwp/debug-test-perf/deploying-and-debugging-uwp-apps)).

## 4. First deployment

Press **F5** and enter the Dev Home PIN if prompted. Expected result:

- The app launches as **JSRF UWP Foundation**.
- The Overview screen says gameplay has not been ported.
- The Input screen reports controller connection, buttons, sticks, and triggers.
- The Assets screen initially reports `base.xbe` as not supplied.
- A / X / B / Y and D-pad navigation work.

If graphics initialization fails, inspect the Visual Studio Output window for the HRESULT. The shell requests a hardware Direct3D device with feature levels 11.0/10.1/10.0; it does not silently substitute a software renderer.

## 5. Optional: supply your own executable for identification

The first launch creates the app-local `Game` folder. Use **Xbox Device Portal → File Explorer / app file explorer** to navigate to this app's:

```text
LocalAppData\<package full name>\LocalState\Game
```

Upload the original US executable as `base.xbe`, then press **A** in the app to rescan. For a complete disc tree, preserve the original relative directory layout; the current shell does not parse or load that tree.

Device Portal also exposes an app-file upload API with optional ZIP extraction. Its `knownfolderid=LocalAppData`, `packagefullname`, and `path` parameters identify the destination [1](https://learn.microsoft.com/he-il/windows/uwp/debug-test-perf/device-portal-api-core). Use the console's own portal and credentials; this project contains no network credentials or upload service.

A hash match means only that the executable matches the upstream reference. It does **not** validate ownership, validate every asset, or enable gameplay. No broad filesystem capability is requested.

Optional asset-manifest validation:

1. On your PC, generate a manifest from your own extracted files: `python tools/make_asset_manifest.py --root <game-root> --output assets.manifest`.
2. Upload `assets.manifest` and the listed files into `LocalState\Game`, preserving relative paths.
3. Press **A** in the app. The Assets screen reports matched/missing/mismatch/error counts.

See `docs/ASSET_MANIFEST.md`. This is still validation only; no asset loader is connected.

## 6. Create an installable package

Recommended:

1. Right-click the project and choose **Publish → Create App Packages** (wording varies by Visual Studio version).
2. Choose **Sideloading**, not Store upload.
3. Select **x64** and the desired configuration.
4. Sign with a development certificate trusted by the target console.
5. Install the resulting package and any required dependencies through Xbox Device Portal, or use Visual Studio remote deployment.

Command-line alternative on Windows:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\scripts\Package-Uwp.ps1 -Configuration Release
```

This produces an **unsigned** `.appx`/`.msix`. It must be signed and trusted before installation. To sign with a certificate already in a Windows certificate store whose publisher matches `CN=JSRF-Dev`:

```powershell
.\scripts\Package-Uwp.ps1 -Configuration Release -CertificateThumbprint <thumbprint>
```

The script never creates or exports a private key. A manual GitHub Actions workflow (`.github/workflows/windows-uwp.yml`) can also build an unsigned Windows artifact; it does not sign or deploy.

## 7. Console smoke-test checklist

Record results before calling the shell console-validated:

- [ ] Package installs and launches in Developer Mode.
- [ ] Text is readable at the console's output resolution with TV-safe margins.
- [ ] First controller connects; unplug/reconnect does not crash or leave stuck input.
- [ ] A rescans; X/B and D-pad switch screens; Y toggles details.
- [ ] Missing, matching, and mismatched `base.xbe` cases report correctly.
- [ ] Suspend/resume and console resolution changes recover cleanly.
- [ ] No original game files are present in the package.
- [ ] Graphics device reset recovery is exercised where practical.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| UWP project will not load | Install the UWP workload **and C++ UWP tools**; retarget to an installed SDK if needed. |
| Cannot connect to Xbox | Developer Mode, signed-in user, same LAN, correct IP, Universal authentication, current PIN. |
| Package architecture error | Build/deploy **x64**, not x86. |
| Publisher/certificate mismatch | Recreate the test certificate for `CN=JSRF-Dev`, or change the manifest publisher to match your certificate. |
| Install rejects unsigned package | Use the Visual Studio signing wizard or sign with a trusted development certificate. |
| Folder picker does not appear | Expected: Xbox does not support folder pickers. Use app-local storage and Device Portal. |
| App shows only diagnostics | Expected: gameplay, audio, and asset loading are not implemented. |
