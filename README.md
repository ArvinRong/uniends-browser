<img src="packaging/uniends-browser.png" width="84" alt="Uniends Browser">

# Uniends Browser

**A WebKit browser for the BlackBerry Q10 and Classic.** Use the physical keyboard to search, swipe to read, or navigate with the Classic trackpad.

English · [简体中文](README.zh-CN.md) · [Install](docs/INSTALL.md) · [Build](docs/BUILD.md) · [Changes](CHANGELOG.md)

**0.14.22.216 · Experimental · BlackBerry 10.3.3 · ARMv7**

Uniends Browser runs as a separate Cascades application. It keeps the address bar at the bottom, puts tabs and history in the left drawer and page actions in the right drawer. The system browser stays installed.

### On the BlackBerry Classic

| Address bar | Tabs and library | Page actions |
| :---: | :---: | :---: |
| ![Example Domain with the bottom address bar focused](docs/screenshots/classic-toolbar.png) | ![Left drawer with bookmarks, history, incognito mode and tabs](docs/screenshots/classic-tabs.png) | ![Right drawer with desktop mode, page zoom and downloads](docs/screenshots/classic-actions.png) |

## Getting started

This source distribution includes build scripts for creating an **unsigned Development Mode BAR** with your own BlackBerry 10 SDK. No SDK, prebuilt BAR, signing keys or signing service are included. See the [source and runtime review](docs/DISTRIBUTION.md) before sharing a build.

- **Install a build** — Check the BAR against the matching SHA-256 value and follow the [installation guide](docs/INSTALL.md). Your device must accept unsigned development packages.
- **Build from source** — Supply the BB10 SDK, [prepare the toolchain and dependencies](docs/DEPENDENCIES.md), then [compile WebKit and package the browser](docs/BUILD.md).

| Action | On the phone |
| --- | --- |
| Open a site | Tap the bottom strip, enter an address and press Return or **Go**. |
| Read a wide page | Pinch for a closer view without reflow. Change page zoom in the right drawer to adjust layout. Mobile mode is the default. |
| Select text | Hold a word and adjust the selection using the on-screen handles. In an editable field, tap again to position the caret. |
| Use the Classic trackpad | Move to an edge and keep swiping to scroll. Faster strokes travel farther. Press at the bottom edge to enter the toolbar. |
| Edit on the Classic | Move horizontally to place the caret. Hold to start selection in a field. In page text, hold to select a word and drag the handles on the screen. |

## Compatibility

The browser uses WPE WebKit 2.54.2, QNX Screen, JavaScriptCore JIT and ARM32 WebAssembly. It includes tabs, bookmarks, history, private sessions and downloads. Files saved to shared storage remain there after a private session ends.

Video, Web Audio, media streams and WebGL are disabled. Resource-heavy pages and sign-in flows may fail. Use disposable data during testing. The legacy .206 shell-only workflow lacks the Classic pointer bridge. Use the full source build for trackpad changes.

## Development

- [Architecture](docs/ARCHITECTURE.md) explains how a trackpad event reaches WebKit and where a frame reaches the screen.
- [Tests](docs/TESTING.md) cover host programs, WebAssembly fixtures, packaging and device checks. [Contributing](CONTRIBUTING.md) describes the local checks.
- [Security](SECURITY.md) explains what to leave out of reports. [File inventory](FILES.txt) lists the published source inputs.

## License

Original project code and documentation owned by Rongl are available under [MIT](LICENSE). See [third-party notices](THIRD_PARTY_NOTICES.md) and the [relinking guide](docs/RELINKING.md) before redistributing a build. This independent project is unaffiliated with BlackBerry.
