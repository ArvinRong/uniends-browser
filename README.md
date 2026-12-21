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

## Build with a local agent

Clone this repository or extract the GitHub source ZIP. Open the directory containing [AGENTS.md](AGENTS.md) in an agent with terminal access and give it this prompt.

> Build and verify a BAR from this source.

If your agent does not load project instructions automatically, tell it to read `AGENTS.md` first. To include installation, replace the placeholder with the phone's current Wi-Fi IP.

> Follow AGENTS.md to build and verify the BAR, then install it over Wi-Fi on my BlackBerry at <phone Wi-Fi IPv4> and launch it.

### Build environments

| Setup | Verification | How to use it |
| --- | --- | --- |
| Windows + WSL2 Ubuntu 24.04 (x86-64) | **Verified, recommended** | Share the checkout and read the Windows SDK through WSL mounts. |
| Windows + Ubuntu 24.04 VM (x86-64) | Optional, untested | Mount the SDK in the VM and build on the VM's Linux disk. |
| Windows + separate Ubuntu 24.04 machine (x86-64) | Optional, untested | Use matching source trees and transfer the Linux outputs back to Windows. |

Linux builds the cross-toolchain, dependencies and WPE WebKit. Windows builds the Cascades shell and packages the BAR. To try a [non-WSL setup](docs/BUILD.md#build-environments), tell the agent which Linux environment to use and where it can read the SDK. Installing an already verified BAR from Windows does not require WSL.

Prepare PowerShell 7, Python 3.9+ and your own Windows BB10 Native SDK (target 10.3.1.995 and host 10.3.1.12) with compatible Java. The agent can fetch pinned public inputs. The first WebKit build may take hours. Expect the local BAR path, version, size and SHA-256. A build alone needs no device.

For installation, unlock the phone, enable Development Mode and connect it to the same trusted LAN. Read the Wi-Fi IP under **Settings → About → Network**. Type the development password only in the local interactive prompt. Check the phone model and IP before confirming. This app updates the same ID as WPE FCC Lab.

## Manual build and installation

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

Original project code and documentation owned by Rongl are available under [MIT](LICENSE). Review the [SDK and library requirements](docs/DISTRIBUTION.md) before building. Public SDK coverage for the web input method calls and redistribution rights for linked startup objects remain unconfirmed. See [third-party notices](THIRD_PARTY_NOTICES.md) and the [relinking guide](docs/RELINKING.md) before redistributing a build. This independent project is unaffiliated with BlackBerry.
