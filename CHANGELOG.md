# Changelog

## 0.14.22.216 — experimental build

Changes since the 0.14.22.206 source baseline.

- **Classic trackpad** — Move between web content, the bottom toolbar and side drawers. The pointer changes over links and text. Edge scrolling responds to stroke speed. Moving over a screen edge can pan a magnified page.
- **Text selection** — Hold on page text to select a word, then use the touchscreen handles. A focused input or textarea has a separate caret and selection path.
- **Input** — Handle release of the language-switch chord and restore trackpad navigation after touchscreen input. Candidate availability also depends on the system input method.
- **Layout** — Desktop layout width and visual magnification are separate. Pinching preserves the selected menu zoom.
- **Build** — Separate host paths from device defaults, package the public CA bundle as `assets/ca-bundle.pem`, and retain compatibility switches for the reference engine.

### Identifying packages

The source rebuild at `12d0182` and earlier test packages share a version number and app identity. The rebuilt unsigned BAR for Development Mode has SHA-256 `712b1ad415d9ee8c03aae44b865fc185ddf76f096f0d12b45762d3f6e24c0b90`. This identifies one local build only. Independent builds can produce other hashes.

### Known limits

Video, Web Audio, media streams and WebGL are disabled. Compatibility with complex sign-in flows and memory-intensive sites varies. Device policies may prevent installation of unsigned builds even with Development Mode enabled.
