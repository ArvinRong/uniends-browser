# Building Uniends Browser 0.14.22.216

Run commands from the checkout root. Use a short checkout path without spaces for the legacy QNX tools. Keep each checkout's generated files in its own `out/` directory.

## Build environments

**Verified default — Windows + WSL2 Ubuntu 24.04 (x86-64).** Open the Windows checkout in Ubuntu using `wslpath -u` to convert the checkout and SDK paths. Both sides see the same `out/` directory. Keep the compiler, dependency builds and WebKit work directory on the Linux filesystem.

Two **untested alternatives** keep the same Ubuntu version, CPU architecture and build scripts. Both still require Windows for the Cascades shell, BAR packaging and the documented Wi-Fi installer.

- **Windows + Ubuntu 24.04 x86-64 VM.** Mount the SDK target and host directories read-only in the guest. Extract the source and build on a native Linux disk in the VM. Use a shared directory to return the completed outputs.
- **Windows + a separate Ubuntu 24.04 x86-64 machine.** Use a trusted machine with private read access to the same SDK directories. Use a local Linux workspace and transfer the completed outputs privately. Keep the SDK, device passwords and signing credentials out of the transfer.

For either alternative, start with clean copies of the same source ZIP or Git commit. Skip `wsl.exe` and `wslpath`. Use the actual Linux mount paths for `BB10_SDK_TARGET` and `BB10_SDK_HOST` in the [dependency guide](DEPENDENCIES.md#host-prerequisites). For example, if the SDK is mounted at `/mnt/bbndk`, use the following paths throughout the Linux build.

```bash
export BB10_SDK_TARGET=/mnt/bbndk/target_10_3_1_995/qnx6
export BB10_SDK_HOST=/mnt/bbndk/host_10_3_1_12/win32/x86
```

Check that both SDK files in [the agent preflight](../AGENTS.md#2-build-the-arm-engine-and-prepare-windows-inputs) are readable before starting the toolchain. Follow the full build below, including the transfer step before packaging. For installation of an existing verified BAR, use the Windows installer directly without a Linux environment.

## Choose a build

For a source build start with [the toolchain and sysroot guide](DEPENDENCIES.md), then follow the engine build below. The quick build is only for testing the shell against the original .206 runtime. It cannot validate engine changes. The .206 runtime lacks the Classic pointer bridge. Use a source build for trackpad testing.

## Inputs

- Windows PowerShell or PowerShell 7 with BB10 Native SDK 10.3.1.995, the matching Windows host tools and a compatible Java runtime. Set `QNX_HOST`, `QNX_TARGET`, `QNX_CONFIGURATION` and `JAVA_HOME` via the SDK environment.
- Ubuntu 24.04 x86-64 for the Linux stages. The quick build uses two QNX archives and a matching SQLite header. Run the preparation script below or supply these three files in `out/host-deps/`. The Windows build checks their hashes.
- A local reference BAR for the quick build. Its SHA-256 is `302f62703bd370402c73a744754de18a8b706d87daeca8705c0401eb9b418619`. The import script verifies each selected entry against `packaging/runtime.sha256`. It excludes the old UI, translations, bootstrap and descriptor.

## Quick build

Prepare host dependencies in Ubuntu. Replace the example path with the existing dependency root.

```bash
export BB10_DEPS=/opt/bb10/deps
bash scripts/prepare-host.sh
```

In a Windows SDK shell run the following commands. Use Python 3.9 or later for the check. The SDK can put its bundled Python 2 ahead of the system Python on PATH, so invoke the Python 3 launcher explicitly.

```powershell
./scripts/import-runtime.ps1 -Bar 'D:/artifacts/Uniends-Browser-0.14.22.206.bar'
./scripts/build.ps1
py -3 tests/check-bar.py out/Uniends-Browser-0.14.22.216.bar
```

The host build uses qcc 4.8.3, moc, lrelease, ntoarm-nm and blackberry-nativepackager. It checks RTTI for the Cascades list item. The package check verifies identity, target architecture, contents and CRCs against the local staging directory. Rebuild the host for shell changes. Rebuild WebKit for changes to engine-side C sources, included fragments or the port patch.

## Engine build with a prepared toolchain

Use the original WPE 2.54.2 tarball matching `patches/upstream.sha256`, Clang 18, Ninja, CMake, pkg-config and WebKit's Linux build prerequisites. Use a dedicated directory on a Linux filesystem for `BB10_WORK`. Reuse it for incremental builds with the same checkout and configuration. Start a new directory if the checkout path, patch or toolchain changes.

The custom QNX prefix supplies ARM GCC 9.3.0, QNX headers, binutils and the target libraries. The dependency root includes these existing outputs

- `sysroot/` with libc++, GLib, Soup, ICU, SQLite, font and graphics dependencies
- `build/runtime-probe/libbb10-aeabi.a` (the compatibility headers come from [the source tree](../deps/compat/))
- `build/glib-networking-qnx/tls/`, `build/gnutls-p11-research/`, `sysroot-p11-research/` and `build/p11-kit-qnx-research/`

[Build these prerequisites](DEPENDENCIES.md) once per SDK and source set. Run from the checkout used for building the dependencies.

```bash
export BB10_DEPS=/opt/bb10/deps
export BB10_TOOLCHAIN=/opt/bb10/toolchain/qnx800
export BB10_SDK_TARGET=/opt/bb10/sdk/target_10_3_1_995/qnx6
export BB10_WORK="$HOME/build/uniends-browser"
export WPE_ARCHIVE=/opt/sources/wpewebkit-2.54.2.tar.xz
bash scripts/build-engine.sh configure
JOBS=6 bash scripts/build-engine.sh build
```

The default `BB10_DIRECT_IMF=ON` enables direct BB10 input sessions. For a separate build without the four undocumented input service lookups, set `export BB10_DIRECT_IMF=OFF` **before both engine commands**. Keep that value for the build. The port omits the direct IMF adapter and uses WPE's standard fallback context. Cascades fields and the native WebView editor keep their own input handling. While WPE owns focus, physical keys use the existing key path. Composition, language switching and suggestions can be unavailable there, especially in empty fields. This option is experimental. Verify [input handoff](TESTING.md) before using it on a device. Check the resulting BAR with `--full --no-direct-imf`.

The first invocation checks the archive and applies the single cumulative patch. The configuration enables ARM32 Wasm BBQ and JavaScript JIT and disables the C loop, DFG and FTL. The build stages four engine components in `out/runtime/`. Keep them together.

For the full source build, prepare the host dependencies, trust libraries and CA bundle in Ubuntu with the matching public Mozilla CA bundle from 2026-10-20. If you already ran this step with the same inputs, keep its outputs. The PowerShell command `./scripts/import-runtime.ps1 -Bar <reference-bar> -SupportOnly` is for mixed builds only.

```bash
BB10_CA_BUNDLE=/opt/bb10/cacert-2026-10-20.pem bash scripts/prepare-host.sh
```

### Transfer and package the full build

After both Linux scripts finish, check the staged runtime in Ubuntu.

```bash
python3 tests/check-engine.py out/runtime
(cd out/runtime && sha256sum -c ../engine.sha256 && sha256sum -c ../trust.sha256)
```

With a shared checkout, continue directly to PowerShell. With separate checkouts, copy these four outputs together to an empty `out/` in the matching Windows checkout. Preserve relative paths and file contents. Do not merge in files from a quick build or a reference BAR.

- `out/host-deps/`
- `out/runtime/` including `upstream-notices.txt`
- `out/engine.sha256`
- `out/trust.sha256`

Run these commands in the Windows SDK shell. The regular `--full` check requires the direct input service. For an intentional diagnostic build only, add `--no-direct-imf` to that check. Keep the diagnostic BAR separate. It has the same application ID and version and can replace a working installation. The Classic can still type digits when the system Alt indicator and language switching are unavailable.

```powershell
./scripts/build.ps1 -RebuiltEngine -RebuiltDependencies
py -3 tests/check-bar.py --full out/Uniends-Browser-0.14.22.216.bar
```

The full engine build generates `out/runtime/upstream-notices.txt` from the pinned dependency and WebKit trees. Keep the compiler source tree available for its runtime licenses. The Windows packager checks [the digest](../packaging/notices.sha256) when both rebuilt switches are selected. For a notice change, inspect the source differences, regenerate with `python3 scripts/collect-notices.py --package` and review the new digest before updating the pin. A quick or mixed build carries only the base notices.

The Linux build checks ARM architecture, runtime dependencies and host symbol availability before writing the local engine manifest. The preparation script normalizes archive timestamps, verifies the public roots and records the two locally built trust libraries. The manifests catch mismatched or stale inputs. They are local build records, not proof of provenance. Keep them with their corresponding outputs.

Use `-RebuiltEngine` alone with the original support libraries. Without these switches, the packager requires the archived runtime hashes. All modes pin the CA bundle, SQLite header and host archives. The build ends with an unsigned BAR and its SHA-256 hash. There is no signing step. Follow the [Development Mode guide](INSTALL.md) to install it on a compatible device. Test the installed browser separately.
