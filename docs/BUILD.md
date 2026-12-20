# Building Uniends Browser 0.14.22.206

Run commands from the checkout root. Use a short checkout path without spaces for the legacy QNX tools. Keep each checkout's generated files in its own `out/` directory. Use the same checkout from Windows and WSL.

## Inputs

- Windows PowerShell or PowerShell 7 with BB10 Native SDK 10.3.1.995, the matching Windows host tools and a compatible Java runtime. Set `QNX_HOST`, `QNX_TARGET`, `QNX_CONFIGURATION` and `JAVA_HOME` via the SDK environment.
- Linux x86-64 or WSL Ubuntu. The quick build uses two QNX archives and a matching SQLite header. Run the preparation script below or supply these three files in `out/host-deps/`. The Windows build checks their hashes.
- A local reference BAR for the quick build. Its SHA-256 is `302f62703bd370402c73a744754de18a8b706d87daeca8705c0401eb9b418619`. The import script verifies each selected entry against `packaging/runtime.sha256`. It excludes the old UI, translations, bootstrap and descriptor.

## Quick build

Prepare host dependencies in WSL. Replace the example path with the existing dependency root.

```bash
export BB10_DEPS=/opt/bb10/deps
bash scripts/prepare-host.sh
```

In a Windows SDK shell run the following commands. Use Python 3.9 or later for the check. The SDK can put its bundled Python 2 ahead of the system Python on PATH, so invoke the Python 3 launcher explicitly.

```powershell
./scripts/import-runtime.ps1 -Bar 'D:/artifacts/Uniends-Browser-0.14.22.206.bar'
./scripts/build.ps1
py -3 tests/check-bar.py out/Uniends-Browser-0.14.22.206.bar
```

The host build uses qcc 4.8.3, moc, lrelease, ntoarm-nm and blackberry-nativepackager. It checks RTTI for the Cascades list item. The package check verifies identity, target architecture, contents and CRCs against the local staging directory. Rebuild the host for shell changes. Rebuild WebKit for changes to engine-side C sources, included fragments or the port patch.

## Engine build with a prepared toolchain

Use the original WPE 2.54.2 tarball matching `patches/upstream.sha256`, Clang 18, Ninja, CMake, pkg-config and WebKit's Linux build prerequisites. Use a dedicated directory on a Linux filesystem for `BB10_WORK`. Reuse it for incremental builds with the same checkout and configuration. Start a new directory if the checkout path, patch or toolchain changes.

The custom QNX prefix supplies ARM GCC 9.3.0, QNX headers, binutils and the target libraries. The dependency root includes these existing outputs

- `sysroot/` with libc++, GLib, Soup, ICU, SQLite, font and graphics dependencies
- `c-overlay/` and `build/runtime-probe/libbb10-aeabi.a`
- `build/glib-networking-qnx/tls/`, `build/gnutls-p11-research/`, `sysroot-p11-research/` and `build/p11-kit-qnx-research/`

Recreating these dependencies from upstream sources is a separate task. A stock NDK alone cannot replace this environment.

```bash
export BB10_DEPS=/opt/bb10/deps
export BB10_TOOLCHAIN=/opt/bb10/toolchain/qnx800
export BB10_SDK_TARGET=/opt/bb10/sdk/target_10_3_1_995/qnx6
export BB10_WORK="$HOME/build/uniends-browser"
export WPE_ARCHIVE=/opt/sources/wpewebkit-2.54.2.tar.xz
bash scripts/build-engine.sh configure
JOBS=6 bash scripts/build-engine.sh build
```

The first invocation checks the archive and applies the single cumulative patch. The configuration enables ARM32 Wasm BBQ and JavaScript JIT and disables the C loop, DFG and FTL. The build stages four engine components in `out/runtime/`. Keep them together.

To supply the remaining trust libraries and CA bundle, use either `./scripts/import-runtime.ps1 -Bar <reference-bar> -SupportOnly` in PowerShell or run the following in WSL with the matching public Mozilla CA bundle from 2026-10-20.

```bash
BB10_CA_BUNDLE=/opt/bb10/cacert-2026-10-20.pem bash scripts/prepare-host.sh
```

Finally run `./scripts/build.ps1 -RebuiltEngine` in PowerShell and repeat the BAR check. This mode permits changed engine binaries and still checks the trust assets. A full runtime import replaces local engine outputs. Use separate output directories or finish one build at a time.
