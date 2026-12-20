#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
cmake -S "$root/deps/libwebp-1.3.2" -B "$root/build/webp-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$root/sysroot" -DBUILD_SHARED_LIBS=OFF -DWEBP_ENABLE_SIMD=OFF \
    -DWEBP_BUILD_ANIM_UTILS=OFF -DWEBP_BUILD_CWEBP=OFF -DWEBP_BUILD_DWEBP=OFF \
    -DWEBP_BUILD_GIF2WEBP=OFF -DWEBP_BUILD_IMG2WEBP=OFF -DWEBP_BUILD_VWEBP=OFF \
    -DWEBP_BUILD_WEBPINFO=OFF -DWEBP_BUILD_WEBPMUX=OFF -DWEBP_BUILD_EXTRAS=OFF
cmake --build "$root/build/webp-qnx" -j"$JOBS"
cmake --install "$root/build/webp-qnx"
