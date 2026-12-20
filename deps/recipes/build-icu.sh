#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/icu-host" "$root/build/icu-qnx-v2"
cd "$root/build/icu-host"
if ! test -f config.status; then
    CC=clang-18 CXX=clang++-18 "$root/deps/icu-74.2/source/configure" \
        --disable-tests --disable-samples --disable-extras --disable-shared --enable-static \
        --prefix="$root/host-icu"
fi
make -j"$JOBS"
cd "$root/build/icu-qnx-v2"
export CC="python3 $task/qnx-compiler.py c"
export CXX="python3 $task/qnx-compiler.py c++"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC'
# ICU74's normalizer uses real dynamic_cast. Its private C++ library must keep
# RTTI even though the JSC caller can be built without it through the C API.
export CXXFLAGS='-O2 -fPIC -fno-exceptions'
if ! test -f config.status || ! grep -q -- '--disable-icuio' config.status; then
    "$root/deps/icu-74.2/source/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
        --with-cross-build="$root/build/icu-host" --disable-tests --disable-samples \
        --disable-extras --disable-tools --disable-icuio --disable-shared --enable-static --disable-dyload \
        --with-data-packaging=static --prefix="$root/sysroot"
fi
make -j"$JOBS"
make install
