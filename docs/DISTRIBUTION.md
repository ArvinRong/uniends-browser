# What can be shared

The repository contains application source, build recipes, tests, documentation, artwork and a patch against WPE WebKit 2.54.2. Original code and documentation owned by Rongl use [MIT](../LICENSE). The [third-party notices](../THIRD_PARTY_NOTICES.md) and [file index](../licenses/WebKit-patch-notices.txt) identify separate upstream terms. Artwork and website content shown in screenshots are outside the code grant. Keep provenance for any visual assets or translations that you redistribute.

## Source repository

Keep the SDK, its headers and libraries, generated sysroots, toolchain binaries, credentials and developer packages outside Git. The local SDK adjustments operate on a copy supplied by the developer. Obtain the [pinned external builder and SDK](DEPENDENCIES.md) separately under their own terms. Retain attribution and mark future modifications with dates. Run both project checks before publishing.

## What the ARM link showed

During the 0.14.22.216 review, the QNX linker resolved Fontconfig's random, initstate and setstate through the SDK archive libcS.a, retaining random.o. The [Fontconfig cross settings](../deps/recipes/fontconfig-qnx.ini) select its existing lrand48 fallback from the device's shared libc. The mkstemp check remains enabled. No change is made to the browser's TLS or web cryptography code. Rebuild dependencies before relinking. Existing BARs do not change.

The revised main engine retained no libcS.a member in the test link map. The bootstrap and both WPE child programs still use a startup object, crt1S.o, matching the BB10 SDK. The Cascades host also links startup objects from the Windows SDK toolchain. GCC runtime objects require their own [runtime exception](../licenses/GCC-exception-3.1.txt) analysis. This evidence is specific to one build. Repeat the checks on the exact files intended for release.

No redistribution permission for those SDK components is asserted here. The installed SDK documentation references an old agreement URL. The applicable accepted agreement and its component schedule were not available for verification. Check the SDK version, object names, distribution channel, notices and terms applicable to end users. Obtain written clarification where needed. Dynamic use of system libraries and copying object code into a binary are separate checks. Do not infer that an ordinary development build is cleared for redistribution.

## Before sharing a BAR

1. Record the exact source revision, configuration, dependency hashes, notices, final BAR hash and hashes for individual files. Obtain the build-specific SDK rights above. Preserve the source and instructions for any separately covered data such as the pinned public suffix list.
2. Review the engine link map, all helper binaries and the host. Use the optional `-LinkMaps` switch with the Windows build to create local `out/host/cascades.map` and `out/host/bootstrap.map`. Keep raw maps private because they contain local paths. Inspect allocated sections, since archive search alone can include discarded sections.
3. Follow the [relinking and source instructions](RELINKING.md). For the source delivery route, make matching code and build materials available along with the binary, include license copies and credits, and preserve applicable rights to modify and debug changes. Check installation information obligations where applicable. Do not apply additional restrictions that conflict with the chosen licenses.
4. Test a changed library through repackaging and installation. If rights, corresponding materials or a usable rebuild path remain unresolved, limit distribution to reviewed project sources. Unsigned development packages still contain compiled third-party code.

[WebKit licensing](https://webkit.org/licensing-webkit/) · [Apache 2.0 §4](https://www.apache.org/licenses/LICENSE-2.0) · [LGPL 2.1 §6](https://spdx.org/licenses/LGPL-2.1-only.html) · [LGPL 3 §4](https://spdx.org/licenses/LGPL-3.0-only.html) · [MPL 2.0 §3](https://www.mozilla.org/en-US/MPL/2.0/)
