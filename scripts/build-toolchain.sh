#!/usr/bin/env bash
# Build the GNU compiler/linker provider in a private prefix. Run on Linux x86-64.
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
export BB10_TOOLCHAIN=${BB10_TOOLCHAIN:?Use a new absolute path ending in /qnx800}
export BBNDK_TARGET=${BB10_SDK_TARGET:?Set the BB10 SDK target root}
export BBNDK_HOST=${BB10_SDK_HOST:?Set the BB10 Windows SDK host root}
dist=${BB10_GNU_SOURCES:?Directory of the three GNU tarballs}
builder=${BB10_BUILDER:?Directory of the unmodified Didacticode builder}
export JOBS=${JOBS:-4}
[[ $(uname -sm) = "Linux x86_64" && $BB10_TOOLCHAIN =~ ^/[A-Za-z0-9._/-]+/qnx800$ ]]
base=$(dirname "$BB10_TOOLCHAIN")
[[ "$base" != / && "$base" != *"/.."* && "$BBNDK_TARGET" =~ ^/[A-Za-z0-9._/-]+$ && "$BBNDK_HOST" =~ ^/[A-Za-z0-9._/-]+$ ]]
[[ -d "$BBNDK_TARGET/usr/include" && -f "$BBNDK_TARGET/armle-v7/lib/gcc/4.8.3/libatomic.a" && -f "$BBNDK_HOST/usr/lib/gcc/arm-unknown-nto-qnx8.0.0eabi/4.8.3/crtbegin.o" ]]
(cd "$builder" && sha256sum -c "$repo/deps/builder.sha256")
(cd "$dist" && sha256sum -c "$repo/deps/gnu.sha256")
export APP_ROOT="$base" QNX_VERSION=qnx800 HOST_SYSTEM=x86_64-linux HOST_CPU_COUNT="$JOBS"
export BBNDK_ABI=arm-unknown-nto-qnx8.0.0eabi
source "$repo/scripts/qnx-env.sh"
export PATH="$base/host-tools/bin:$PATH"
if [[ ! -f "$base/.uniends-toolchain-raw-v1" ]]; then
    mkdir -p "$base"
    [[ -z $(ls -A "$base") ]] || { echo 'Choose a new, empty parent directory' >&2; exit 2; }
    mkdir -p "$base/builder/bin" "$base/downloads"
    cp "$builder/"{binutils-2.35,gcc-9.3.0}.patch.tar.gz "$base/builder/"
    cp "$dist/"{autoconf-2.69,binutils-2.35,gcc-9.3.0}.tar.xz "$base/downloads/"
    # Only ARM objects and the C headers are needed from the Windows SDK.
    # Do not copy the Windows host's DLLs or deployment tools to Linux.
    # Keep the SDK include tree intact. The pinned builder normally patches
    # it for GNU libstdc++, which this Clang/libc++ port does not build.
    sed -e '/# patch QNX headers/,/rm qnx-include.patch/d' \
        -e 's|^DIST_DIR=.*|DIST_DIR="$APP_ROOT/downloads"|' \
        -e '/cp -r .*BBNDK_HOST.*usr\/lib\/\*/d' -e '/cp .*WORK_DIR.*\/bin\/\*/d' \
        "$builder/build.sh" > "$base/builder/build.sh"
    printf 'unset PYTHONPATH\n' > "$base/builder/env.sh"
    cat > "$base/builder/download.sh" <<'EOF'
BUGURL=didacticode.ca/contact
BINUTILS_SRC=binutils-2.35
GCC_SRC=gcc-9.3.0
gcc_ver=9.3.0
doDownload() { :; }
doExtract() {
    for src in "$BINUTILS_SRC" "$GCC_SRC"; do
        if [[ ! -d "$SRC_DIR/$src" ]]; then
            tar -xJf "$DIST_DIR/$src.tar.xz" -C "$SRC_DIR" || exit 1
        fi
    done
}
EOF
    touch "$base/.uniends-toolchain-raw-v1"
fi
if [[ ! -x "$base/host-tools/bin/autoconf" ]]; then
    tar -xf "$base/downloads/autoconf-2.69.tar.xz" -C "$base"
    (cd "$base/autoconf-2.69"; ./configure --prefix="$base/host-tools"; make -j"$JOBS"; make install)
fi
cd "$base/builder"
bash build.sh binutils install
bash build.sh gcc install
bash build.sh libgcc install
# Binutils adds host headers such as bfd.h to the prefix. Compare every
# SDK file by relative name and actual bytes, including on a resumed build.
python3 "$repo/tests/check-sdk-headers.py" "$BBNDK_TARGET/usr/include" "$QNX_INC"
(cd "$QNX_INC" && sha256sum --quiet -c "$repo/deps/sdk-headers.sha256")
"$QNX_BIN/$QNX_ABI-gcc" -dumpversion
test -f "$QNX_PREBUILT_GCCLIB/../4.8.3/libatomic.a"
test -f "$QNX_PREBUILT/usr/lib/libscreen.so"
