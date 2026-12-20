#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/gpg-error-qnx"
cd "$root/build/gpg-error-qnx"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
# Prefer the selected SDK's mutex ABI to a byte dump from any one device.
python3 "$task/qnx-compiler.py" c -std=c11 -c "$task/qnx-mutex-layout.c" -o lock-layout.o
"$QNX_BIN/$QNX_ABI-objcopy" -O binary -j .bb10_mutex lock-layout.o lock-layout.dat
size=$(wc -c < lock-layout.dat)
test "$size" -gt 0
bytes=$(od -An -v -tu1 lock-layout.dat | xargs | tr ' ' ',')
sed -e "s/@BYTES@/$bytes/" -e "s/@SIZE@/$size/" "$task/lock-obj-pub.qnx.h.in" \
    > "$root/deps/libgpg-error-1.47/src/syscfg/lock-obj-pub.qnx.h"
if ! test -f config.status; then
    "$root/deps/libgpg-error-1.47/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
        --disable-shared --enable-static --disable-nls --prefix="$root/sysroot"
fi
# A failed mkheader may leave a truncated generated file whose timestamp
# otherwise makes make treat it as complete.
if test -f src/gpg-error.h && ! grep -q '#endif.*GPG_ERROR_H' src/gpg-error.h; then
    rm -f src/gpg-error.h
fi
make -j"$JOBS"
make install
