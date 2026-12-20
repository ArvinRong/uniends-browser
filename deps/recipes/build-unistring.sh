#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/unistring-qnx"
cd "$root/build/unistring-qnx"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
if ! test -f config.status; then
    "$root/deps/libunistring-1.1/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
      --disable-shared --enable-static --disable-nls --prefix="$root/sysroot"
fi
make -C lib -j"$JOBS"
make -C lib install
