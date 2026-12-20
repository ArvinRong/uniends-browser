#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
cmake -S "$root/deps/nghttp2-1.59.0" -B "$root/build/nghttp2-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-jsc-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$root/sysroot" -DENABLE_LIB_ONLY=ON -DENABLE_SHARED_LIB=OFF \
    -DENABLE_STATIC_LIB=ON -DBUILD_TESTING=OFF
cmake --build "$root/build/nghttp2-qnx" -j"$JOBS"
cmake --install "$root/build/nghttp2-qnx"
