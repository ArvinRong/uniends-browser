# Source and relinking guide

The Cascades host loads the WPE shared library. The library itself incorporates static archives. Replacing one of those archives requires relinking the engine, even when an application loads that engine dynamically.

## Identify the inputs

Start from the exact source revision attached to the package. The clean 0.14.22.216 build used revision `12d0182`. The version string alone does not distinguish earlier development packages. Compare the complete BAR digest and verify the archives against the source locks in [the dependency guide](DEPENDENCIES.md). Save both the pre-change and modified source, including local patches.

The [link inventory](../licenses/engine-archives.list) lists 47 archive names observed in the main WPE link rule. They cover the following groups.

| Group | Relevant inputs | What to keep |
| --- | --- | --- |
| WPE and WebCore | WebKit objects, PAL, Skia, xdgmime | Original tarball, port patch, platform files, generation scripts and bundled notices |
| Networking | GLib and GIO, libsoup, glib-networking, GnuTLS, Nettle, Hogweed, GMP, libtasn1, libidn2, libunistring, libgcrypt, libgpg-error | Matching sources including Ubuntu patches, port recipes, generated headers and final link instructions |
| Graphics and data | ICU, FreeType, HarfBuzz, fontconfig, codecs, SQLite, XML, libpsl and supporting libraries | Source archives, generated tables, matching data and individual notices |
| Runtime | libc++, ARM helpers, libatomic and compiler-provided runtime objects | Exact toolchain and SDK versions. Verify rights to any runtime object before redistribution |
| Host and dynamic pieces | SQLite and ARM helpers also link into the host. p11-kit and its trust module ship as shared libraries | Host sources, PowerShell build recipe, trust library sources and any modifications |

Ninja's archive list does not identify individual selected objects, implicit compiler libraries or all direct object inputs. The SDK, sysroot and signing credentials are external. See [third-party notices](../THIRD_PARTY_NOTICES.md) for the component-specific review.

## Rebuild with a change

1. Reproduce the unmodified build using [Dependencies](DEPENDENCIES.md) and [Build](BUILD.md). Keep the resulting BAR and manifests separate. Use another clean checkout and fresh dependency and WebKit directories for the change.
2. For WebKit changes, run the configure step, then apply your change inside `$BB10_WORK/wpewebkit-2.54.2` before building. For a static library, add the patch to its recipe after verified extraction and before compilation. Use a fresh prefix so completed-step markers cannot skip the change. Preserve original checksums and keep local modifications under version control.
3. Rebuild the affected libraries, then rebuild the complete WebKit targets. Keep WebProcess, NetworkProcess, injected bundle and engine together. Run `bash scripts/prepare-host.sh` with the pinned CA bundle. If changing either host archive, inspect the member list and update the corresponding allowlist in `scripts/build.ps1` only for your reviewed local build.
4. Transfer the four output groups from the build guide. Run `./scripts/build.ps1 -RebuiltEngine -RebuiltDependencies` and the BAR check. Compare hashes and test the changed behavior on a device that accepts your package. See [Installation](INSTALL.md).

Capture the actual link rules locally in the Linux checkout. They include absolute paths, so keep them out of Git.

```sh
mkdir -p out
ninja -C "$BB10_WORK/build" -t commands WebProcess NetworkProcess WPEInjectedBundle > out/link-commands.log
python3 tests/check-engine.py out/runtime
python3 scripts/collect-notices.py
```

## Distribution review

The MIT grant for original contributions permits modification. Other components keep their own terms. For a BAR, assemble the exact covered sources, modifications, build and installation instructions, full notices and any additional application code or linkable objects required under the applicable licenses. Verify actual relinking by a recipient and review any signing limitations. A list of hashes or a link to a different upstream revision is insufficient for that review. These steps do not authorize redistributing the BlackBerry SDK or signing material.
