#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-zlib-qnx.py"
python3 "$task/patch-libpng-qnx.py"
cmake -S "$root/deps/zlib-1.3.dfsg" -B "$root/build/zlib-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build "$root/build/zlib-qnx" --target zlibstatic -j"$JOBS"
install -m 0644 "$root/build/zlib-qnx/libz.a" "$root/sysroot/lib/libz.a"
install -m 0644 "$root/deps/zlib-1.3.dfsg/zlib.h" "$root/build/zlib-qnx/zconf.h" "$root/sysroot/include/"
cmake -S "$root/deps/libpng1.6-1.6.43" -B "$root/build/png-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$root/sysroot" -DPNG_SHARED=OFF -DPNG_STATIC=ON \
    -DPNG_TESTS=OFF -DPNG_TOOLS=OFF -DPNG_HARDWARE_OPTIMIZATIONS=OFF \
    -DZLIB_INCLUDE_DIR="$root/sysroot/include" -DZLIB_LIBRARY_RELEASE="$root/sysroot/lib/libz.a"
cmake --build "$root/build/png-qnx" -j"$JOBS"
cmake --install "$root/build/png-qnx"
