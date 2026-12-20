#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/gcrypt-qnx"
cd "$root/build/gcrypt-qnx"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
export PKG_CONFIG_LIBDIR="$root/sysroot/lib/pkgconfig"
# QNX exports syslog but the supplied SDK has no syslog.h.  Disable only
# optional self-test logging; cryptographic self-tests remain enabled.
export ac_cv_func_syslog=no
if ! test -f config.status || grep -q '^#define HAVE_SYSLOG 1' config.h; then
    "$root/deps/libgcrypt20-1.10.3/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
        --disable-shared --enable-static --disable-asm --disable-doc --with-libgpg-error-prefix="$root/sysroot" \
        --prefix="$root/sysroot"
fi
make -j"$JOBS"
make install
