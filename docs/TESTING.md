# Regression tests

## Linux host

Use a C compiler with ASan and UBSan, pkg-config, GLib development headers and SQLite development files. If only the SQLite runtime is available, set `SQLITE_INCLUDE` to the directory containing the matching header. Run from the repository root.

```bash
bash tests/run.sh
```

The runner builds 11 test programs in a temporary directory. They cover address parsing, tabs, dialogs, clipboard conversion, Unicode offsets, IME key ownership and composition, shell actions, SQLite storage and library models. Tests use temporary databases.

## Device fixtures

Use Clang 18 with wasm-ld and a local HTTP server reachable by the test phone. Bind the server to the test interface and stop it after testing.

```bash
bash tests/wasm-arm32/build.sh
python3 -m http.server 18743 --bind "$TEST_INTERFACE_IP" --directory tests
```

Open each path relative to the test server. Serve Wasm files as `application/wasm`.

| Path | Operation and expected result |
| --- | --- |
| `/wasm-arm32/browser.html` | Check main thread, Worker, streaming, memory growth and tail calls. Look for `WASM_BROWSER_PASS`. Enter `1bb0` and press Return to get `INPUT_PASS`. |
| `/pages/word-caret-tap.html` | Tap an input once to focus, then inside a word. Check the caret, magnifier, selection and drag handles. Switch IME, commit text and use Backspace. |
| `/pages/touch-scroll.html` | Compare ordinary scrolling, JS cancellation and CSS touch restrictions. Check taps, slow drags, reversals and release. |

## Q10 smoke check

1. Install the checked BAR through a compatible device deployment setup. Record device model, OS version, package version and whether this was a clean install or update.
2. Launch from the icon. Confirm first paint, page navigation, collapsed address bar, back/forward, pinch zoom and touch input.
3. Open populated bookmarks and history, select entries and return. Use disposable test entries. Check normal and private session isolation, downloads and explicit cross-app copy/paste.
4. Open the mobile Baidu home page and scroll while the feed is initializing. Ensure the visible item stays nearby after load and the manual return-to-top action works. Compare with a normal page containing a delayed image of known size.
5. On a failed check record the observed behavior and a minimal reproduction. Keep personal browsing data and device logs outside the repository.
