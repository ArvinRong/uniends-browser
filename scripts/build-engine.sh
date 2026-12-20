#!/usr/bin/env bash
# Usage: bash scripts/build-engine.sh [configure|build]
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
task="$repo/src"
root=${BB10_DEPS:?Set BB10_DEPS to the QNX dependency tree}
work=${BB10_WORK:?Set BB10_WORK to a dedicated Linux build directory}
export QNX_TARGET=${BB10_TOOLCHAIN:?Set BB10_TOOLCHAIN to the qnx800 prefix}
export QNX_HOST="$QNX_TARGET/x86_64-linux"
export QNX_ARCH=armle-v7 QNX_ABI=arm-blackberry-qnx8eabi
export QNX_INC="$QNX_TARGET/include" QNX_BIN="$QNX_TARGET/bin"
export QNX_PREBUILT="$QNX_TARGET/$QNX_ABI"
export QNX_PREBUILT_BIN="$QNX_HOST/$QNX_ABI/bin"
export QNX_PREBUILT_LIBEXEC="$QNX_HOST/$QNX_ABI/lib"
export QNX_PREBUILT_GCCLIB="$QNX_PREBUILT_LIBEXEC/gcc/$QNX_ABI/9.3.0"
export PATH="$QNX_BIN:$QNX_PREBUILT_BIN:$PATH"
export PKG_CONFIG_LIBDIR="$root/sysroot/lib/pkgconfig"
src="$work/wpewebkit-2.54.2"
build="$work/build"
mode=${1:-build}
case "$mode" in configure|build) ;; *) echo 'Expected configure or build' >&2; exit 2;; esac
for input in "$QNX_TARGET/bin/arm-blackberry-qnx8eabi-gcc" "$root/sysroot/lib/libc++.a" \
    "$root/c-overlay/stddef.h" "$root/build/runtime-probe/libbb10-aeabi.a"; do
    [[ -f "$input" ]] || { echo "Missing $input" >&2; exit 1; }
done
mkdir -p "$work"
patch="$repo/patches/wpewebkit-2.54.2-bb10.patch"
digest=$(sha256sum "$patch" | cut -d' ' -f1)
if [[ ! -e "$src" ]]; then
    archive=${WPE_ARCHIVE:?Set WPE_ARCHIVE to the upstream WPE 2.54.2 tar.xz}
    expected=$(cut -d' ' -f1 "$repo/patches/upstream.sha256")
    echo "$expected  $archive" | sha256sum --check -
    temp=$(mktemp -d "$work/unpack.XXXXXXXX")
    trap 'rm -rf -- "$temp"' EXIT
    tar -xJf "$archive" -C "$temp"
    git -C "$temp/wpewebkit-2.54.2" apply --whitespace=nowarn "$patch"
    echo "$digest" > "$temp/wpewebkit-2.54.2/.uniends-patch"
    mv -T "$temp/wpewebkit-2.54.2" "$src"
fi
if [[ ! -f "$src/.uniends-patch" || $(<"$src/.uniends-patch") != "$digest" ]]; then
    echo 'Source tree does not match the patch. Choose an empty BB10_WORK directory.' >&2
    exit 1
fi
cc -std=c99 -D_DEFAULT_SOURCE -O2 "$src/Source/ThirdParty/unifdef/unifdef.c" -o "$work/unifdef"
glib_args=()
source "$repo/scripts/cmake-args.sh"
if [[ "$mode" == configure ]]; then exit 0; fi
ninja -C "$build" -j "${JOBS:-6}" WebProcess NetworkProcess WPEInjectedBundle
out="$repo/out/runtime"
mkdir -p "$out"
for binary in lib/libWPEWebKit-2.0.so.1 lib/libWPEInjectedBundle.so bin/WPEWebProcess bin/WPENetworkProcess; do
    "$QNX_TARGET/bin/arm-blackberry-qnx8eabi-strip" --strip-unneeded -o "$out/${binary##*/}" "$build/$binary"
done
