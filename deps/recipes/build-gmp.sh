#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-gmp-qnx.py"
mkdir -p "$root/build/gmp-qnx"
cd "$root/build/gmp-qnx"
export CC="python3 $task/qnx-compiler.py c"
export CC_FOR_BUILD=/usr/bin/cc
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
if ! test -f config.status || ! test -f gmp.h; then
    "$root/deps/gmp-6.3.0+dfsg/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
        --disable-shared --enable-static --disable-assembly --prefix="$root/sysroot"
fi
make -j"$JOBS"
make install
