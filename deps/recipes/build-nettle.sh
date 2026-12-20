#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/nettle-qnx"
cd "$root/build/nettle-qnx"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
export CPPFLAGS="-I$root/sysroot/include"
export LDFLAGS="-L$root/sysroot/lib"
export PKG_CONFIG_LIBDIR="$root/sysroot/lib/pkgconfig"
if ! test -f config.status; then
    "$root/deps/nettle-3.9.1/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
        --disable-shared --enable-static --disable-assembler --prefix="$root/sysroot"
fi
# Build only the target libraries. Optional example programs expect newer
# OpenSSL headers than the BB10 SDK and are not needed by GnuTLS.
make -j"$JOBS" libnettle.a libhogweed.a
make install-headers install-static install-pkgconfig
