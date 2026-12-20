#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/libidn2-qnx"
cd "$root/build/libidn2-qnx"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
export CPPFLAGS="-I$root/sysroot/include"
export LDFLAGS="-L$root/sysroot/lib"
export PKG_CONFIG_LIBDIR="$root/sysroot/lib/pkgconfig"
if ! test -f config.status; then
    "$root/deps/libidn2-2.3.7/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
      --disable-shared --enable-static --disable-nls --with-libunistring-prefix="$root/sysroot" --prefix="$root/sysroot"
fi
make -C gl -j"$JOBS"
make -C unistring -j"$JOBS"
make -C lib -j"$JOBS"
make -C lib install
install -m 644 libidn2.pc "$root/sysroot/lib/pkgconfig/libidn2.pc"
