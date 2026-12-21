# Building the BB10 toolchain and sysroot

This is the source route. It does not require a previous BAR or another browser checkout. Start in a fresh checkout. The SDK, builder patch archives, source cache and generated libraries all stay outside Git. Use Linux x86-64 (Ubuntu 24.04 under WSL2 in development). Keep the build directories in the Linux filesystem. Use simple absolute paths without spaces or shell metacharacters.

## Host prerequisites

Use the Windows BlackBerry 10 Native SDK target 10.3.1.995 with host 10.3.1.12, including ARM libraries for GCC 4.8.3. Point the Linux build at the two SDK directories mounted from Windows. Windows still uses the original SDK for the Cascades shell. The Linux toolchain is a separate prefix.

On Ubuntu, start with the following build packages. Package installation is a separate administrator operation.

```bash
sudo apt-get install build-essential clang-18 lld-17 lld-18 cmake ninja-build meson pkg-config \
  git curl binutils patch dpkg-dev xz-utils zstd bzip2 unzip autoconf automake libtool \
  gettext gawk texinfo flex bison gperf libgmp-dev libmpfr-dev libmpc-dev \
  python3 python3-setuptools python3-jinja2 python3-yaml perl ruby tcl-dev \
  libglib2.0-dev libxml2-utils libsqlite3-dev libicu-dev zlib1g-dev libffi-dev
```

Use a dedicated directory per toolchain and per dependency set. The example below assumes a cache populated as described in the next two sections. The `/mnt/d/bbndk/` paths illustrate the verified Windows + WSL2 Ubuntu 24.04 setup. For the [untested VM or separate Linux host options](BUILD.md#build-environments), substitute the actual SDK mount paths on that machine. Keep the remaining work directories on its local Linux disk.

```bash
export BB10_SDK_TARGET=/mnt/d/bbndk/target_10_3_1_995/qnx6
export BB10_SDK_HOST=/mnt/d/bbndk/host_10_3_1_12/win32/x86
export BB10_BUILDER=$HOME/dist/BB10-Tools
export BB10_GNU_SOURCES=$HOME/dist/gnu
export BB10_SOURCES=$HOME/dist/ubuntu
export BB10_TOOLCHAIN=$HOME/bb10/compiler/qnx800
export BB10_DEPS=$HOME/bb10/deps
export BB10_WORK=$HOME/bb10/wpe
export WPE_ARCHIVE=$HOME/dist/wpewebkit-2.54.2.tar.xz
export BB10_CA_BUNDLE=$HOME/dist/cacert-2026-10-20.pem
export JOBS=4
```

## Populate the cache automatically

After setting the paths above, run [fetch-inputs.sh](../scripts/fetch-inputs.sh) from the project root. This covers the cache preparation in sections 1 and 2. Continue with `bash scripts/build-toolchain.sh` and section 3, or follow [the complete agent workflow](../AGENTS.md). Skip the manual download loop when the cache is ready.

```bash
bash scripts/fetch-inputs.sh
bash scripts/fetch-inputs.sh --offline
```

The first command downloads missing inputs. The second verifies a populated cache without using the network. The script accepts the same Ubuntu `--mirror` arguments as [fetch.py](../deps/fetch.py). It uses the three locked files from [bb10-gcc9](https://github.com/extrowerk/bb10-gcc9/tree/4e163669c021dba5bfae88cb7fa1f5c97dca5e8c), GNU archives, the WPE release, a dated curl CA extract, and the pinned public suffix list. To reproduce that dated list it restores the publication metadata lines to the source at the recorded Git revision and requires a byte-for-byte digest match to the published file. It never downloads the BlackBerry SDK. Review external code and its terms before building. Caches and generated files stay outside the public source inventory.

## 1. Cross compiler and QNX system libraries

Obtain the [Didacticode BB10 toolchain builder](https://didacticode.ca/blog/development-tools-for-blackberry-10) separately. The exact inputs in [builder.sha256](../deps/builder.sha256) are the original build script and the binutils and GCC patch tarballs. The builder directory must contain these files directly. Put autoconf 2.69, binutils 2.35 and GCC 9.3.0 in the GNU archive directory. The script checks [gnu.sha256](../deps/gnu.sha256) and the builder checksums before running any builder code.

```bash
mkdir -p "$BB10_GNU_SOURCES"
for name in autoconf/autoconf-2.69 binutils/binutils-2.35 gcc/gcc-9.3.0/gcc-9.3.0; do
    curl -fL "https://ftp.gnu.org/gnu/$name.tar.xz" -o "$BB10_GNU_SOURCES/${name##*/}.tar.xz" || exit 1
done
bash scripts/build-toolchain.sh
"$BB10_TOOLCHAIN/bin/arm-blackberry-qnx8eabi-gcc" -dumpmachine
```

Start with an empty parent for `qnx800`, a new `BB10_DEPS` and a new `BB10_WORK`. Earlier prefixes contain patched headers and cached compiler flags. Keep them separate. The prefix name follows the builder ABI. Do not substitute a modern QNX SDP of the same name.

The build stages the SDK include tree, ARM start files and libraries. It applies the builder's patches only to binutils and GCC, skips its target-header patch, and builds binutils, the GCC driver and libgcc. The target C++ runtime is LLVM libc++. [The full header comparison](../tests/check-sdk-headers.py) checks each original file against the staged copy by relative path and contents. Binutils also installs its own headers. The [pinned hashes](../deps/sdk-headers.sha256) check the subset previously touched by the builder and port before compiling dependencies or WebKit. Recreate a prefix on mismatch.

Clang searches the project's [compatibility headers](../deps/compat/) before the unmodified SDK include tree. They use `#include_next` and scoped definitions to expose C declarations to libc++, preserve packing and avoid C++ macro collisions. The [GLib adjustment](../deps/adjust-headers.py) is confined to the separately built gettext header. The compiler targets ARMv7 little endian, Thumb, softfp and emulated TLS. [qnx-env.sh](../scripts/qnx-env.sh) sets the search paths. [qnx-compiler.py](../deps/recipes/qnx-compiler.py) invokes Clang 18 for compilation and the QNX GNU driver for linking.

The WebKit link uses a [GCC specs file](../cmake/qnx-wpe.specs) to select Ubuntu LLD 17. The driver supplies the QNX ABI and start files. LLD resolves backward references among the static archives. The child executables use the BB10 loader at `/usr/lib/ldqnx.so.2`. Keep GNU ld in the toolchain for dependency builds.

## 2. Pinned source cache

[The source lock](../deps/sources.sha256) pins Ubuntu Noble source descriptors, LLVM 18.1.3's original archive and a public suffix snapshot. Each verified `.dsc` pins its original tarballs, packaging changes and detached signatures by SHA-256. Check the provenance of any archives supplied by another builder. The digest check reproduces the pinned inputs and is not an independent signing-key audit.

- Provide the [public suffix list](https://publicsuffix.org/list/public_suffix_list.dat) as `$BB10_SOURCES/public-suffix-list-current.dat`. The pinned snapshot has VERSION `2026-10-31_14-17-28_UTC` and COMMIT `73f8cc701c084fe07d888ec552b2f0b53281a674`. The live URL changes. Use an archived copy matching the pin. A new snapshot needs a deliberate lock update and public-suffix tests.
- Use [WPE WebKit releases](https://wpewebkit.org/releases/) for `wpewebkit-2.54.2.tar.xz`. The engine script checks [upstream.sha256](../patches/upstream.sha256).
- Supply the [curl Mozilla CA extract](https://curl.se/docs/caextract.html) matching the dated bundle above. The exact digest is the `native/assets/test-ca.pem` entry of [runtime.sha256](../packaging/runtime.sha256). The legacy reference archive and staging directory retain that name. New packages install these same public roots as `native/assets/ca-bundle.pem`. Never substitute a private certificate, signing key or local interception CA.

```bash
mkdir -p "$BB10_SOURCES"
python3 deps/fetch.py "$BB10_SOURCES"
python3 deps/fetch.py "$BB10_SOURCES" --offline
```

The downloader checks the live Ubuntu pool first and falls back on HTTP 404 to the [2026-11-01 snapshot](https://snapshot.ubuntu.com/ubuntu/20261101T000000Z/). Both use the same pinned checksums. To replace these defaults, pass one or more `--mirror https://.../ubuntu` roots that expose a `pool/` directory, or prepopulate the flat cache with the locked files. Use `--offline` alone on a disconnected builder. An existing file with the wrong hash causes an error. The builder verifies the cache again before extraction.

## 3. Target sysroot

```bash
bash scripts/build-deps.sh
bash tests/check-sysroot.sh
SQLITE_INCLUDE="$BB10_DEPS/sysroot/include" bash tests/run.sh
bash scripts/prepare-host.sh
```

The dependency driver runs these stages in order. See [build-deps.sh](../scripts/build-deps.sh) for the exact commands and [recipes](../deps/recipes/) for package-specific patches.

| Output under BB10_DEPS | Purpose |
| --- | --- |
| `deps/` | Verified Ubuntu source trees unpacked with their distribution patches and selected LLVM subtrees |
| `sysroot/include/c++/v1`, `sysroot/lib/` | Target headers, libc++, libc++abi and static target libraries |
| `build/runtime-probe/libbb10-aeabi.a` | ARM memory helpers from compiler-rt |
| `build/sqlite-hostgen/`, `sysroot/lib/libsqlite3.a` | Native SQLite code generator and separately compiled ARM amalgamation |
| `build/cross.ini` | Meson cross file with target-only pkg-config search paths |
| `build/host-tasn1/` | Linux ASN.1 generator used by the target p11-kit build |
| `sysroot-p11-research/`, `build/p11-kit-qnx-research/` | ARM p11-kit library, headers and loadable trust module |
| `build/gnutls-p11-research/` | PKCS#11-enabled GnuTLS used in the final engine link |
| `build/glib-networking-qnx/tls/` | Static GIO TLS backend and base library |

ICU uses a native tools build followed by a cross build. The graphics stack includes the compression and image libraries, FreeType, HarfBuzz, fontconfig and epoxy. The network build includes GLib/GIO, libpsl, IDN, nghttp2, libsoup, the GnuTLS prerequisites and the static TLS backend. Both GnuTLS builds use the C API only. The optional C++ bindings are disabled to avoid a dependency on GNU libstdc++. The first GnuTLS install supplies configure-time metadata. The final link uses the explicit provider build. Keep the entire dependency directory, including the listed build subdirectories.

A failed step leaves `logs/<step>.log`. Fix the first error and repeat the same command at the same paths. Only successful steps receive a marker in `completed/`. Use a fresh prefix after changing archives, SDK, compiler, paths or previously completed recipes. The driver rejects other populated directories. Reduce JOBS on a memory-limited host.

Continue with [the engine and BAR build](BUILD.md#engine-build-with-a-prepared-toolchain).
