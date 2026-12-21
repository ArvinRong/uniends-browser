# Third-party inventory and release review

Original code and documentation owned by Rongl are available under the [MIT License](LICENSE). The grant covers only those contributions. Third-party source, patch context, derived files, SDK material, logos and third-party images retain their applicable terms. The browser name and artwork are outside the code license. Preserve existing notices. The WebKit patch must be read together with the license headers of the upstream files it changes.

The [three Classic screenshots](README.md#on-the-blackberry-classic) were supplied by the device owner. They show the browser displaying [Example Domain](https://example.com/). The displayed page content and third-party marks are outside the MIT code grant.

The [source index](licenses/SOURCES.sha256) records the exact upstream paths and SHA-256 values of selected license texts. The [relinking guide](docs/RELINKING.md) maps the build inputs and describes how to replace a static dependency. These materials support source review. Binary distribution still requires review of the actual package and the method for providing corresponding source.

## Ported source

[WebKit patch notices](licenses/WebKit-patch-notices.txt) index every file in the BB10 diff and preserve associated headers and dated changes. The four paths added to the upstream tree include three JavaScriptCore files retaining Apple BSD terms. The port's QNXAlignedAllocation.h is a project addition. Keep the notices together with the patch.

- WTF Int128.cpp and Int128.h carry copyright 2017 The Abseil Authors, under the [Apache License 2.0](licenses/Apache-2.0.txt). The LLVM exception applies only to components that grant it.
- The generated simdutf header is accompanied by [the upstream MIT notice](licenses/simdutf.txt). Skia changes are subject to the [Skia terms](licenses/Skia.txt) and individual notices.
- For the two xdgmime headers retain the offered LGPL alternative and the original dual-license notices. See [Library GPL 2](licenses/LGPL-2.0.txt) and [LGPL 2.1](licenses/LGPL-2.1.txt). Check each file's version and later-version permission separately.
- Preserve the upstream BSD conditions, disclaimers and credits in any required binary materials. A patch inventory covers only the ported files. Additional unmodified code enters the binary.

See the [distribution review](docs/DISTRIBUTION.md) for the boundary between this repository and generated artifacts.

## Evidence

The exact revisions and archive checksums are in [WPE](patches/upstream.sha256), [dependency sources](deps/sources.sha256), [GNU tools](deps/gnu.sha256) and [the external builder](deps/builder.sha256). Match the source commit, toolchain, archive set, build configuration and package hash. Review the final linker inputs, including static archives, in the generated Ninja build. ELF dynamic dependencies alone omit statically linked code. A link input can include unused objects.

After building from source on Ubuntu with the [documented environment](docs/DEPENDENCIES.md), run:

```sh
python3 scripts/collect-notices.py
```

This writes `out/third-party-evidence.txt` locally. It includes upstream notices, per-file distribution copyright inventories, selected source headers and checksums. It uses the MPL text from Ubuntu's base-files package. Some upstream trees include tools, tests or disabled features. Check file headers and the final linked subset before publishing a curated notice bundle. The collector does not confer distribution rights or replace corresponding source.

## Review by component

| Inputs | Evidence and review scope |
| --- | --- |
| WPE WebKit 2.54.2, WebCore, JavaScriptCore, WTF, bmalloc | [WebKit licensing](https://webkit.org/licensing-webkit/), WebCore LICENSE-APPLE and LICENSE-LGPL-2 / 2.1, JavaScriptCore COPYING.LIB, WTF subcomponent licenses and individual source headers. Preserve the BB10 patch and all build scripts for the shipped revision. |
| Bundled Skia, skcms and xdgmime | Skia and skcms LICENSE files, xdgmime source headers with alternative AFL and library GPL terms. Review included resources and generated sources too. |
| GLib / GIO / GObject / GModule, glib-networking, libsoup | Static inputs. Check LGPL terms per file, including the older library license in libsoup. The TLS backend uses GnuTLS. |
| GnuTLS core, libtasn1, libgcrypt, libgpg-error | Static libraries. Separate library terms from command-line utilities. See GnuTLS LICENSE, libtasn1 COPYING, both doc/COPYING.LESSER files and the other libraries' COPYING.LIB files. |
| GMP, Nettle / Hogweed, libidn2, libunistring | Check LGPLv3-or-later and alternative GPL terms per compiled file. Include the Unicode data notices where applicable. Do not infer the entire TLS chain's terms solely from GnuTLS. |
| p11-kit and trust provider | Two shared components. Review p11-kit COPYING, distribution metadata and bundled third-party code. Preserve the QNX changes. |
| libpsl, public suffix data | Review libpsl LICENSE and the [MPL 2.0](https://www.mozilla.org/MPL/2.0/) notice on the pinned [Public Suffix List](https://publicsuffix.org/list/). Keep the exact data revision, including the source commit in the file header, available. |
| CA bundle | Review the [Mozilla CA extract](https://curl.se/docs/caextract.html), its certificate source, attribution, distribution terms and update process. The checked archive digest is in packaging/runtime.sha256. Do not ship private keys, device data or locally trusted interception roots. |
| Brotli, zlib, libpng, libwebp / SharpYUV, libjpeg-turbo | Preserve upstream copyright, compression and image notices, including WebP PATENTS and the libjpeg-turbo LICENSE.md and README.ijg terms. This software is based in part on the work of the Independent JPEG Group. |
| FreeType, fontconfig, HarfBuzz, ICU | Review the FreeType license choice and credit, fontconfig and HarfBuzz COPYING files and ICU's Unicode and data notices. The pinned ICU source archive has a dangling LICENSE symlink. Its distribution copyright inventory is included for review. System fonts are external. |
| SQLite, libxml2, Expat, libffi, PCRE2, nghttp2, libepoxy, libxkbcommon | Check SQLite public-domain dedication, XML per-file notices, and each project's LICENSE, LICENCE or COPYING files. SQLite is also linked into the Cascades host. |
| LLVM 18 compiler-rt, libc++, libc++abi, libunwind | Review each LICENSE.TXT and the applicable LLVM exceptions for linked runtime code. |
| GNU tools, GCC runtime, QNX headers and startup objects, Qt and Cascades | Compiler tools and SDK are separately supplied. Check exact runtime provenance, including libgcc and the SDK's 4.8.3 libatomic.a. GCC 9's runtime exception alone does not establish rights for SDK objects. Determine whether the [GCC runtime exception](https://www.gnu.org/licenses/gcc-exception-3.1.html) applies to the actual mixed build. Check SDK terms separately. Do not include the SDK or a copied sysroot in a public archive. |

## Before distributing a BAR

1. Identify the applicable licenses of the linked objects and resources, including third-party assets, runtime support and modifications. Build a reviewed notice bundle with the required copyright statements, credits and full license texts.
2. Prepare the exact corresponding source, patches and build/install instructions for covered components. Verify that the pinned archives remain obtainable. Hashes alone cannot replace source delivery.
3. For static combinations, check [LGPL 2.1 sections 5 and 6](https://www.gnu.org/licenses/old-licenses/lgpl-2.1.en.html) and [LGPL 3 section 4](https://www.gnu.org/licenses/lgpl-3.0.en.html) as applicable. Determine what application code, linkable objects, scripts and installation information recipients need to rebuild with modified libraries. Test that workflow with the actual BB10 packaging and signing constraints.
4. Confirm the chosen project terms and any device distribution terms permit the required uses. Retain the release manifest and sign-off with the exact binary hash. A successful developer install only verifies that particular deployment setup.
