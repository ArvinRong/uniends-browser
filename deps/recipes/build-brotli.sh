#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
cmake -S "$root/deps/brotli-1.1.0" -B "$root/build/brotli-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF
cmake --build "$root/build/brotli-qnx" --target brotlidec brotlicommon -j"$JOBS"
install -m 0644 "$root/build/brotli-qnx/libbrotlidec.a" "$root/build/brotli-qnx/libbrotlicommon.a" "$root/sysroot/lib/"
install -d "$root/sysroot/include/brotli"
install -m 0644 "$root/deps/brotli-1.1.0/c/include/brotli/"*.h "$root/sysroot/include/brotli/"
