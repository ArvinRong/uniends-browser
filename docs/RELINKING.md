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

## Prepare an offline source review kit

Run [prepare-source-kit.py](../scripts/prepare-source-kit.py) on Linux with a clean Git checkout and the variables from [Dependencies](DEPENDENCIES.md). The kit is a local review artifact. It must be checked against a specific release before distribution.

```sh
python3 scripts/prepare-source-kit.py
rev=$(git rev-parse --short=12 HEAD)
kit="$PWD/out/source-review-$rev.tar"
dir=$(mktemp -d)
tar -xf "$kit" -C "$dir"
(cd "$dir" && sha256sum --quiet -c SHA256SUMS)
```

The project tree is under `project/`. The `REVISION` file records the commit. The included `dist/` holds the original WebKit archive, the pinned Ubuntu descriptors and payloads, LLVM, the public suffix data, three GNU archives and the public CA bundle. Set BB10_SOURCES to the extracted dist/ubuntu, BB10_GNU_SOURCES to dist/gnu, WPE_ARCHIVE and BB10_CA_BUNDLE to the matching files in dist. Follow [Build](BUILD.md) using the extracted project. Recompute checksums after any intentional changes and preserve the patch against the original.

The kit excludes the SDK, external builder and its patch archives, local toolchain and object files. Verify separate availability and rights for any required builder changes, especially if relying on runtime exceptions. Supply the applicable materials for the actual libraries you use, including additional local modifications. Review license notices in full. Keep any prerequisite with unresolved rights out of a public attachment. The kit alone does not resolve these issues.

## Substitute a static library in a local build

Use a trusted local Ninja build configured with the documented compiler environment. The helper reuses its existing objects and response files. It accepts explicitly linked archives with matching basenames. It checks that replaced members contribute sections and rejects retained libcS.a members. Changes to headers, ABI or library dependencies require a fresh build.

```sh
source scripts/qnx-env.sh
# First rebuild the changed GLib archive separately for the same ARM ABI.
python3 scripts/relink-engine.py out/changed /path/to/modified/libglib-2.0.a
cp out/runtime/{libWPEInjectedBundle.so,WPEWebProcess,WPENetworkProcess} out/changed/
python3 tests/check-engine.py out/changed
(cd out/changed && sha256sum libWPEWebKit-2.0.so.1 libWPEInjectedBundle.so WPEWebProcess WPENetworkProcess > engine.sha256)
```

Verify the intended change in the new ELF. In a separate packaging checkout, copy the four changed-set ELF files to out/runtime and the generated engine.sha256 to out. Stage the matching upstream-notices.txt, trust libraries, CA data, host dependencies and trust manifest from the matching build. Follow the Windows steps in [Build](BUILD.md) with both rebuilt switches. Verify the BAR before [installing it](INSTALL.md). Keep the baseline and modified outputs separate.

## Rehearse a GLib change without installing it

Use a trusted, completed build with the GLib Meson build directory intact. Run these commands in the Linux project with the original build variables. Use a fresh output directory for every run. The [test helper](../tests/relink-glib-probe.py) compiles a copy of gstrfuncs.c with an extra read-only marker, then replaces just that member of a copy of the ARM archive. It leaves the installed GLib and baseline engine unchanged.

```bash
set -euo pipefail
source scripts/qnx-env.sh
python3 scripts/collect-notices.py --directory out/review-notices
(cd out/review-notices && sha256sum --quiet -c SHA256SUMS)
python3 tests/relink-glib-probe.py out/probe-library
python3 scripts/relink-engine.py out/probe-engine out/probe-library/libglib-2.0.a
cp out/runtime/{libWPEInjectedBundle.so,WPEWebProcess,WPENetworkProcess} out/probe-engine/
python3 tests/check-engine.py out/probe-engine
(cd out/probe-engine && sha256sum libWPEWebKit-2.0.so.1 libWPEInjectedBundle.so WPEWebProcess WPENetworkProcess > engine.sha256)
python3 - <<'PY'
from pathlib import Path
for directory, expected in [('runtime', False), ('probe-engine', True)]:
    data = (Path('out') / directory / 'libWPEWebKit-2.0.so.1').read_bytes()
    if (b'UNIENDS_GLIB_RELINK_PROBE_V1' in data) != expected:
        raise SystemExit('Unexpected GLib marker in ' + directory)
PY
```

Follow the separate Windows packaging steps above with `out/probe-engine` as the changed set. Use `-LinkMaps` for both builds. Compare the extracted engine in each BAR with the staged engine and check the marker again. Never release the probe build. This tests a link and package change. It cannot establish installability or validate library behavior on a phone.

Keep the unpacked notice records and their checksum index separate from the source tar. The collector includes optional code and build tools. Match the records to actual link inputs and retain upstream data and attribution terms. Record external builder hashes separately. The [distribution review](DISTRIBUTION.md) lists additional checks for the SDK and other runtime components.
