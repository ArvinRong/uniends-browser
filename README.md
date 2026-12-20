# Uniends Browser

Uniends Browser is an experimental BlackBerry 10 browser for ARMv7. The 0.14.22.206 baseline pairs a native Cascades shell with WPE WebKit 2.54.2, a QNX Screen presenter, JavaScriptCore JIT and an ARM32 WebAssembly backend.

- [Build a BAR or configure the engine](docs/BUILD.md)
- [Run host tests and check a device](docs/TESTING.md)
- [File inventory](FILES.txt)

The development target is a BlackBerry Q10 running BB10 10.3.3. The package uses the existing `com.rongl.bb10.modernfccwpe` application identity. Installing it may update an existing copy. The descriptor requests internet and shared-file access for browsing and downloads. Device installation depends on the target's signing and deployment setup.

## Source map

| Location | Role |
| --- | --- |
| `src/bootstrap.c` | Set up the sandbox, runtime paths and process entry point |
| `src/modern-cascades-host.cpp` | Host the WebView, coordinate gestures, input, focus and lifecycle |
| `src/browser-shell/` | Browser controls, tabs, library, downloads, dialogs and translations |
| `src/bb10-*` | WPE platform, Screen presentation, IPC, networking, IME and shared logic |
| `patches/` | Upstream archive checksum and the complete BB10 source delta |
| `cmake/`, `scripts/`, `packaging/` | Cross-build settings, build tools, package identity and runtime hashes |
| `tests/` | Host regression programs, BAR validation and device fixtures |

## Baseline boundaries

The SDK, prepared QNX dependency tree, matching runtime binaries, device credentials and deployment tools are external inputs. The default build uses verified engine assets from a local reference package. Source builds also need the custom cross-toolchain and dependency tree. The current configuration disables video, Web Audio, media streams and WebGL. The engine includes opt-in diagnostic paths. Review these before distributing builds.

This is a local preparation snapshot. Project licensing and third-party redistribution review are pending. Preserve upstream copyright and license notices. See [WebKit licensing](https://webkit.org/licensing-webkit/).
