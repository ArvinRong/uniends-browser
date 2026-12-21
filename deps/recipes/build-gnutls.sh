#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/gnutls-qnx"
cd "$root/build/gnutls-qnx"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
export CPPFLAGS="-I$root/sysroot/include"
export LDFLAGS="-L$root/sysroot/lib"
export PKG_CONFIG_LIBDIR="$root/sysroot/lib/pkgconfig"
python3 "$task/patch-gnutls-qnx.py"
# The engine uses GnuTLS' C API. Its optional C++ bindings require libstdc++.
if ! test -f config.status || ! grep -q -- '--disable-cxx' config.status || grep -q '^#define HAVE_KERN_ARND 1' config.h; then
    "$root/deps/gnutls28-3.8.3/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
        --disable-cxx --disable-shared --enable-static --disable-doc --disable-tests --disable-tools --disable-nls \
        --without-p11-kit --without-idn --with-included-unistring --prefix="$root/sysroot"
fi
make -j"$JOBS"
if grep -q '^#define HAVE_KERN_ARND 1' config.h; then echo 'Unexpected KERN_ARND after configure refresh' >&2; exit 1; fi
make install
