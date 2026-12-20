#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
cmake -S "$root/deps/freetype-2.13.2+dfsg" -B "$root/build/freetype-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$root/sysroot" -DBUILD_SHARED_LIBS=OFF \
    -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_BROTLI=OFF -DFT_REQUIRE_BROTLI=ON \
    -DBROTLIDEC_INCLUDE_DIRS="$root/sysroot/include" -DBROTLIDEC_LIBRARIES="$root/sysroot/lib/libbrotlidec.a" \
    -DFT_DISABLE_PNG=OFF -DFT_REQUIRE_PNG=ON -DFT_DISABLE_ZLIB=OFF -DFT_REQUIRE_ZLIB=ON \
    -DZLIB_INCLUDE_DIR="$root/sysroot/include" -DZLIB_LIBRARY_RELEASE="$root/sysroot/lib/libz.a" \
    -DPNG_PNG_INCLUDE_DIR="$root/sysroot/include/libpng16" -DPNG_LIBRARY_RELEASE="$root/sysroot/lib/libpng16.a"
cmake --build "$root/build/freetype-qnx" -j"$JOBS"
cmake --install "$root/build/freetype-qnx"
