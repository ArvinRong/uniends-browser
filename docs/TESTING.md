# Regression tests

## Physical keyboard and punctuation

Use a plain web text field with synthetic text. Compare it with a native text field on the same phone.

- Press Sym once. Expect the system picker without a stray Ó. Pick one symbol and check it appears once. Reopen the picker and dismiss it without choosing. Confirm the field remains unchanged.
- Compare parentheses and underscore with a native plain text field in both Chinese and English. Match the active keyboard's punctuation settings. Verify digits, URL and password entry independently.
- Test held Alt and locked Alt separately. For the locked case, hold Alt until the indicator appears and release it before pressing T three times, then Y, U and W on the Classic QWERTY layout. Compare all characters with the native field. Unlock Alt and check that T types a normal letter again. Repeat after switching focus.

## Input session comparison

Build separate packages with `BB10_DIRECT_IMF=ON` and `OFF` as described in [Build](BUILD.md). Use `--full` for the regular package and `--full --no-direct-imf` for the experimental one. Check that the opposite mode fails for each package. Before each installation record the package digest. The same application ID replaces the previous build.

1. Use a local page with an empty text field, a prefilled text field, a textarea and a password field. Use synthetic text only. Test the address bar independently.
2. In each field type a letter, change languages with Alt+Return, compose a Chinese word, commit it, then press Backspace. Check that the language chooser closes and each key acts once. Verify that Alt+Return never submits a form. Compare English suggestions with a system text field on the same device.
3. Tap the same nonempty field again to enter native editing. Drag the caret, switch fields, then switch apps and return. Check the selection, composition and first key after each transition. Repeat on the Classic using its trackpad.
4. Compare WPE focus and native editor focus separately. Record missing composition as a limitation even when physical keys work. Do not log entered text or clipboard contents.
5. On a Classic with a QWERTY keypad, hold Alt and check the system indicator. Test Alt+W (1), Alt+J (semicolon) and Alt+A (@) separately. Try releasing Alt before the other key. Confirm each glyph appears once, ordinary typing resumes, and Alt+Return still switches languages. Use the corresponding printed keys on other layouts. Digits alone cannot verify a working input session.

## Packaged notices

Extract `native/assets/THIRD-PARTY-NOTICES.txt` from a local BAR. Verify its UTF-8 credits, original MIT grant, applicable LGPL texts and upstream records. In a disposable source build, change one byte of `out/runtime/upstream-notices.txt`. Both the full build and the full package check must reject that input. Restore the original before further tests.

## Linux host

Use a C compiler with ASan and UBSan, pkg-config, GLib development headers and SQLite development files. If only the SQLite runtime is available, set `SQLITE_INCLUDE` to the directory containing the matching header. Run from the repository root.

```bash
bash tests/run.sh
```

The runner builds 12 test programs in a temporary directory. They cover address parsing, tabs, dialogs, clipboard conversion, Unicode offsets, IME key ownership, cross-thread input delivery, focus retirement and deletion acknowledgement, trackpad bounds and edge handoff, shell actions, SQLite storage and library models. Tests use temporary databases.

## Pre-publication checks

Run in a clean checkout with Python 3 and Git. For a local source build, pass the package that was just checked against the staging directory.

```sh
python3 tests/check-public-tree.py
python3 tests/check-public-tree.py --bar out/Uniends-Browser-0.14.22.216.bar
```

Run `python3 tests/check-project.py` to check document links, version numbers, Python syntax, embedded screenshot metadata and the hashes in the license index. Also review screenshots visually for personal information before committing them.

The first command checks FILES.txt, current non-ignored files and reachable Git history. The second also examines uncompressed package entries. Review reported categories locally without publishing log excerpts containing sensitive data. Patterns do not cover arbitrary secrets or nested archives. Review authors, package identity, assets and license material separately. The legacy reference runtime can contain original developer paths. Use a fresh source build for the package check.

## Cross compiler and target headers

After any toolchain, dependency or WebKit build, rerun the complete byte comparison from the checkout. A missing, modified or hard-linked original must fail. Additional binutils headers are allowed.

```bash
python3 tests/check-sdk-headers.py "$BB10_SDK_TARGET/usr/include" "$BB10_TOOLCHAIN/include"
```

With the [source build environment](DEPENDENCIES.md) set, run `bash tests/check-sysroot.sh` after the dependency build. It checks SDK hashes and both header include orders, compiles C11 and C++23 probes, links small C and C++ programs, checks the ARM loader, exercises libc++ with the QNX and GLib headers and verifies the selected TLS provider configuration. The C++ runtime was built with exceptions disabled, so use `-fno-exceptions` in standalone samples. Inspect the first failing compiler or linker invocation before starting WebKit.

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

## Classic trackpad

Run `node tests/trackpad-editor-test.js` to check the editor routine against a synthetic DOM. Use the physical Classic for the following tests.

1. Use a source build and load `/pages/trackpad.html`. Compare the white page before and after touching the trackpad. The whole view should stay white. Check that the pointer tip turns the target green and one press and release produces exactly one click.
2. Move between the hyperlink, ordinary sentence and blank background. Check for a hand, I-beam and arrow respectively. Hold the trackpad down on a word of the ordinary sentence for half a second and release. Compare with a touch long press. Check the word highlight, both handles and copy menu. Moving the trackpad must leave both ends fixed. Drag each handle by touch, then dismiss selection and verify a short click still follows the link. Tap a blank area, then move the trackpad. Repeat after a touch scroll and after a pinch. On the first stroke the pointer must reappear and move, and the mousemove counter must increase. Press on the button to check its click counter. Repeat three times without leaving the app. Try once with a touch before the first trackpad stroke after startup, then repeat after switching into and out of private mode. Verify physical typing and Backspace in the field after each change of input source. Follow with short slow and fast strokes of the same physical length. Fast motion should cover more pixels, while a slow reversal should not coast.
3. At the bottom edge of the viewport, midway through the grid, compare equal-length slow and fast strokes on the trackpad without zooming. Wait at least half a second between strokes and compare the absolute Y distances on the Last scroll line. Fast strokes should scroll farther. Avoid the end of the document where travel is clipped. Repeat at the top and the two horizontal edges. Reverse direction while still touching the pad. The pointer should move back into the page immediately. After lifting, a short slow stroke should not inherit the preceding speed. Press and release at the last row to enter the toolbar. Check that no extra click reached the page. Navigate up to return to the document.
4. Before zooming, push past the right edge until "Right edge" appears and then return to "Left edge". Pinch to zoom in on the grid. Push past each of the four edges and check the grid moves under the pointer until reaching the page boundary. Check that reversing direction first moves the pointer back into the page.
5. Open each drawer by touch and by trackpad. Navigate vertically, then tap the physical Back key. The drawer should close and the app should remain in the foreground. Open Bookmarks, enter search and press Back twice. Check search closes first, followed by a return to the left drawer with Bookmarks focused. Repeat with a history day and History. Verify opening a list item navigates without reopening the drawer.
6. Check the idle field background lines up with the vertical dividers at both ends. Select the address with the trackpad. The solid blue highlight should span the toolbar height. Activate the field and check that only the URL and Go remain. Navigate right, left, then right again before typing anything. Press Back to abandon editing. Repeat with edited text and press Go to navigate.
7. Change tabs or switch applications during a press. Check that a lost press does not activate a link.
8. Move over the single-line field. Check for an I-beam, click inside and move horizontally by one character. On the second line of the textarea swipe up or down to reach the paragraph start or end. Lift and repeat in the same direction at the boundary to leave the field.
9. In a focused text field, press and hold for half a second in the middle of a word. Release and move right and then left across the starting point. Verify only the moving end changes. Long press must not bring up an empty menu. Click once and check the five distinct action icons. Copy the selected text and paste into the other field. Then place the caret, click once, choose Select and move the end across the anchor. Repeat after a screen tap, with disposable text only.
10. Repeat the same input sequence in Mobile and Desktop modes on the same local page. On the test page, use the menu to set desktop zoom to 100%, 120% and 150%. Expect layout widths near 1536, 1280 and 1024 CSS pixels respectively. Pinch to magnify, then pinch back. The layout width and menu percentage should stay fixed while the visual viewport changes. Restart at 150% and verify it persists. Reset to the default 120% and check that the 1280 px ruler fits. The wider blue strip deliberately overflows. Check the viewport width stays stable when the toolbar collapses. First use an unsent message draft as a native control. Compare English predictions for the same partial word with Show Predictions enabled. In the first web field hold Alt, press Return, release Return, then release Alt. Repeat in the opposite release order. The language list should close without another tap, and the chord must not submit the form. Check typing and press Backspace once before and once after moving the caret with the trackpad. Each press should remove one character. Switch modes with a field focused and check the old overlay and candidate session close. Tap the field again, switch languages, commit a Chinese character and delete it. Move the pointer after scrolling by touch, then enter the toolbar and return to the document.

## Q10 smoke check

1. Install the checked BAR through a compatible device deployment setup. Record device model, OS version, package version and whether this was a clean install or update.
2. Launch from the icon. Confirm first paint, page navigation, collapsed address bar, back/forward, pinch zoom and touch input.
3. Open populated bookmarks and history, select entries and return. Use disposable test entries. Check normal and private session isolation, downloads and explicit cross-app copy/paste.
4. Open the mobile Baidu home page and scroll while the feed is initializing. Ensure the visible item stays nearby after load and the manual return-to-top action works. Compare with a normal page containing a delayed image of known size.
5. On a failed check record the observed behavior and a minimal reproduction. Keep personal browsing data and device logs outside the repository.


## Engine and package consistency

From the checkout root run `python3 tests/check-engine.py out/runtime` on Linux. The test reads the ARM ELF headers, dynamic dependencies, runtime search paths and the symbols the host resolves from its engine. It does not execute ARM code.

To exercise the build guards, use a disposable checkout. After a source build, move `out/engine.sha256` outside the checkout and run `./scripts/build.ps1 -RebuiltEngine -RebuiltDependencies`. It must stop before packaging. Restore the manifest, build again and run the BAR test in [BUILD.md](BUILD.md). A local rebuild can have different binary hashes even when both builds pass.
