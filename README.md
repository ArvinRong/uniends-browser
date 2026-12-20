# Uniends Browser

Uniends Browser is an experimental BlackBerry 10 browser for ARMv7. Version 0.14.22.216 pairs a native Cascades shell with WPE WebKit 2.54.2, a QNX Screen presenter, JavaScriptCore JIT and an ARM32 WebAssembly backend.

- [Build the cross compiler and dependency sysroot](docs/DEPENDENCIES.md)
- [Build a BAR or configure the engine](docs/BUILD.md)
- [Run host tests and check a device](docs/TESTING.md)
- [File inventory](FILES.txt)

Development targets include the BlackBerry Q10 and Classic (Q20) running BB10 10.3.3. The Classic trackpad requires a source build. The package uses the existing `com.rongl.bb10.modernfccwpe` application identity. Installing it may update an existing copy. The descriptor requests internet and shared-file access for browsing and downloads. Device installation depends on the target's signing and deployment setup.

## Source map

| Location | Role |
| --- | --- |
| `src/bootstrap.c` | Set up the sandbox, runtime paths and process entry point |
| `src/modern-cascades-host.cpp` | Host the WebView, coordinate gestures, input, focus and lifecycle |
| `src/browser-shell/` | Browser controls, tabs, library, downloads, dialogs and translations |
| `src/bb10-*` | WPE platform, Screen presentation, IPC, networking, IME and shared logic |
| `patches/` | Upstream archive checksum and the complete BB10 source delta |
| `deps/` | Pinned source inputs and target dependency recipes |
| `cmake/`, `scripts/`, `packaging/` | Cross-build settings, build tools, package identity and runtime hashes |
| `tests/` | Host regression programs, BAR validation and device fixtures |

## Baseline boundaries

The source build uses a separately supplied BB10 SDK and checksummed source archives. The optional shell-only workflow uses an existing .206 runtime. No SDK files, device credentials or generated binaries belong in the repository. The current engine configuration disables video, Web Audio, media streams and WebGL.

This is a local preparation snapshot. Project licensing and final redistribution approval are pending. See the [third-party inventory and release review](THIRD_PARTY_NOTICES.md). Preserve upstream copyright and license notices. See [WebKit licensing](https://webkit.org/licensing-webkit/).
