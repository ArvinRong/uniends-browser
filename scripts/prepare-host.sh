#!/usr/bin/env bash
set -euo pipefail
root=${BB10_DEPS:?Set BB10_DEPS to the QNX dependency tree}
repo=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$repo/out/host-deps"
cp "$root/sysroot/lib/libsqlite3.a" "$repo/out/host-deps/libsqlite3-qnx.a"
cp "$root/build/runtime-probe/libbb10-aeabi.a" "$repo/out/host-deps/"
cp "$root/sysroot/include/sqlite3.h" "$repo/out/host-deps/"
if [[ -n ${BB10_CA_BUNDLE:-} ]]; then
    mkdir -p "$repo/out/runtime"
    cp "$root/sysroot-p11-research/lib/libp11-kit.so.0.3.1" "$repo/out/runtime/libp11-kit.so.0"
    cp "$root/build/p11-kit-qnx-research/trust/p11-kit-trust.so" "$repo/out/runtime/p11-kit-trust-qnx.so"
    cp "$BB10_CA_BUNDLE" "$repo/out/runtime/test-ca.pem"
fi
