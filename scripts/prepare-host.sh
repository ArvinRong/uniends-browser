#!/usr/bin/env bash
# Prepare Windows host inputs without copying compiler archives into Git.
set -euo pipefail
root=${BB10_DEPS:?Set BB10_DEPS to the QNX dependency tree}
repo=$(cd "$(dirname "$0")/.." && pwd)
out="$repo/out"
mkdir -p "$out/host-deps"
# GNU ar from the cross SDK may record member timestamps. Rebuild just the
# archive index and metadata, preserving every object and its link order.
ar=${BB10_TOOLCHAIN:+$BB10_TOOLCHAIN/bin/arm-blackberry-qnx8eabi-ar}
ar=${ar:-ar}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
repack() {
    local src=$1 dst=$2
    shift 2
    [[ $("$ar" t "$src") = "$(printf '%s\n' "$@")" ]] || { echo "Unexpected members: $src" >&2; exit 1; }
    (cd "$tmp"; "$ar" x "$src"; "$ar" rcsD "$dst" "$@")
    cp "$tmp/$dst" "$out/host-deps/"
}
repack "$root/sysroot/lib/libsqlite3.a" libsqlite3-qnx.a sqlite3.c.o
repack "$root/build/runtime-probe/libbb10-aeabi.a" libbb10-aeabi.a \
    aeabi_memcpy.S.o aeabi_memmove.S.o aeabi_memset.S.o
cp "$root/sysroot/include/sqlite3.h" "$out/host-deps/"
if [[ -n ${BB10_CA_BUNDLE:-} ]]; then
    expected=$(awk '$2 == "native/assets/test-ca.pem" {print $1}' "$repo/packaging/runtime.sha256")
    echo "$expected  $BB10_CA_BUNDLE" | sha256sum -c -
    mkdir -p "$out/runtime"
    # Local ELF file symbols include absolute CRT paths even after remapping __FILE__.
    strip_tool="$BB10_TOOLCHAIN/bin/arm-blackberry-qnx8eabi-strip"
    "$strip_tool" --strip-unneeded -o "$out/runtime/libp11-kit.so.0" \
        "$root/sysroot-p11-research/lib/libp11-kit.so.0.3.1"
    "$strip_tool" --strip-unneeded -o "$out/runtime/p11-kit-trust-qnx.so" \
        "$root/build/p11-kit-qnx-research/trust/p11-kit-trust.so"
    cp "$BB10_CA_BUNDLE" "$out/runtime/test-ca.pem"
    (cd "$out/runtime"; sha256sum libp11-kit.so.0 p11-kit-trust-qnx.so > ../trust.sha256)
fi
