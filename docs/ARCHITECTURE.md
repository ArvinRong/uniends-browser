# Architecture

[Project home](../README.md) · [Build](BUILD.md) · [Device tests](TESTING.md)

## From launch to a visible page

```text
BB10 launcher
  └─ bootstrap → Cascades host and browser shell
                   ├─ WPE UI process in the host
                   │    ├─ WPEWebProcess → WebCore, JavaScriptCore, layout and paint
                   │    └─ WPENetworkProcess → GLib, libsoup and TLS
                   └─ QNX Screen view and native controls
```

[Bootstrap](../src/bootstrap.c) resolves the sandbox, font configuration, engine and trust module paths. The [Cascades host](../src/modern-cascades-host.cpp) loads the engine and resolves the BB10 bridge. The [shell](../src/browser-shell/browser-shell.cpp) owns the toolbar and drawers. A shell-only upgrade must match the engine's exported symbols. Run [the interface check](../tests/check-engine.py) against the complete engine directory.

[The WPE adapter](../src/bb10-wpe-browser.c) creates the view and network session. Private browsing uses an ephemeral session. [The QNX IPC integration](../src/bb10-connection-qnx.inc) wakes the host for queued work. [The platform view](../src/bb10-wpe-view.c) and [Screen presenter](../src/bb10-screen-presenter.c) handle the display surface. A successful navigation callback alone does not prove that the first frame is visible.

## Finding the right layer

| Symptom | Start here | Check |
| --- | --- | --- |
| A link misses after magnification | [Host](../src/modern-cascades-host.cpp), [layout zoom](../src/bb10-layout-zoom.h) | Compare menu zoom, visual viewport, toolbar state and hit coordinates. |
| Pointer stops after touch | [Trackpad policy](../src/bb10-trackpad.h), [WPE view](../src/bb10-wpe-view.c) | Separate pointer visibility from event delivery and inspect focus ownership. |
| A key arrives twice | [IME route](../src/bb10-wpe-ime.inc), [key ledger](../src/bb10-ime-key-ledger.c) | Compare input ownership and release order. Avoid logging typed text. |
| Selection changes after release | [WPE adapter](../src/bb10-wpe-browser.c), [editor fixture](../tests/trackpad-editor-test.js) | Distinguish document selection from an editable field and exercise both. |
| A download is missing | [Download handling](../src/bb10-download.inc), [shell list](../src/browser-shell/browser-downloads.cpp) | Check shared-file permission and distinguish on-disk files from private session entries. |
| HTTPS fails | [TLS backend](../src/bb10-tls-backend.c), [BAR descriptor](../packaging/bar-descriptor.xml) | Verify trust library versions and the public CA digest. Keep certificate validation enabled. |

## Build boundary

Linux produces the ARM libraries, child programs and manifests. Windows builds the Cascades host and packages those outputs with the public CA bundle, translations and icon. The upstream diff lives in [the port patch](../patches/wpewebkit-2.54.2-bb10.patch). Keep generated trees outside Git. To update an archive, follow the [relinking guide](RELINKING.md).
