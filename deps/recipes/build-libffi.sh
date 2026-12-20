#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-libffi-qnx.py"
(cd "$root/deps/libffi-3.4.6" && ./autogen.sh)
mkdir -p "$root/build/libffi-qnx"
cd "$root/build/libffi-qnx"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC'
if ! test -f config.status || test "$root/deps/libffi-3.4.6/configure" -nt config.status; then
    "$root/deps/libffi-3.4.6/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
        --disable-shared --enable-static --disable-docs --prefix="$root/sysroot"
fi
make -j"$JOBS"
make install
