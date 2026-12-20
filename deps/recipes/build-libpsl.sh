#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
if ! test -f "$root/build/libpsl-qnx/meson-private/coredata.dat"; then
    meson setup "$root/build/libpsl-qnx" "$root/deps/libpsl-0.21.2" --cross-file "$root/build/cross.ini" \
        --prefix "$root/sysroot" --libdir lib --buildtype release -Dc_std=gnu11 \
        -Druntime=libicu -Dbuiltin=true -Ddocs=false \
        -Dpsl_file="$root/deps/public-suffix-list-current.dat"
else
    meson configure "$root/build/libpsl-qnx" -Dpsl_file="$root/deps/public-suffix-list-current.dat"
fi
ninja -C "$root/build/libpsl-qnx" -j"$JOBS" src/libpsl.a
meson install -C "$root/build/libpsl-qnx" --no-rebuild --tags devel
