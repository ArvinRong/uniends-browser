# Contributing

Start with [architecture](docs/ARCHITECTURE.md) and [testing](docs/TESTING.md). Include the device model, BB10 version, package revision, interaction sequence and expected result in a bug report. Use a local fixture when a site requires authentication. Follow [the security guidance](SECURITY.md) for sensitive issues.

## Local checks

On Ubuntu 24.04, install a C compiler with sanitizers, pkg-config, GLib and SQLite development headers, Python 3, Node.js 22, Clang 18 and LLD 18. From the checkout root, run:

```sh
python3 tests/check-public-tree.py
python3 tests/check-project.py
UBSAN_OPTIONS=halt_on_error=1 bash tests/run.sh
node tests/trackpad-editor-test.js
bash tests/wasm-arm32/build.sh
```

When adding or removing tracked files, update [FILES.txt](FILES.txt). Keep source archives, SDK files, BARs, credentials and device logs outside Git. Preserve third-party headers and update [the inventory](THIRD_PARTY_NOTICES.md) when changing libraries.

The [CI workflow](.github/workflows/ci.yml) checks the source tree and history, verifies license hashes and documentation links, parses scripts, runs Linux and Node tests and compiles WebAssembly fixtures. It uses no device, signing credentials or proprietary SDK. Run the [full build](docs/BUILD.md) and relevant hardware tests separately for changes to runtime behavior.

## Pull requests

Keep a change focused and include a regression test when possible. State what was exercised on Linux, Windows and hardware. Include the before and after behavior for gestures, focus or rendering changes. Avoid publishing personal browsing data. Submit only material you can contribute under the [project license](LICENSE) or the applicable upstream terms.
