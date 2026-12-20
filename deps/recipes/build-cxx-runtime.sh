#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/prepare-c-headers.py"
python3 "$task/patch-libcxx-qnx.py"
cmake -S "$root/deps/llvm-toolchain-18_18.1.3/runtimes" -B "$root/build/cxx18-v3" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$root/sysroot" \
    '-DLLVM_ENABLE_RUNTIMES=libcxx;libcxxabi' \
    -DLIBCXX_ENABLE_SHARED=OFF -DLIBCXX_ENABLE_STATIC=ON \
    -DLIBCXXABI_ENABLE_SHARED=OFF -DLIBCXXABI_ENABLE_STATIC=ON \
    -DLIBCXX_ENABLE_STATIC_ABI_LIBRARY=ON -DLIBCXXABI_USE_LLVM_UNWINDER=OFF \
    -DLIBCXX_HAS_PTHREAD_API=ON -DLIBCXXABI_HAS_PTHREAD_API=ON \
    -DLIBCXX_ENABLE_EXCEPTIONS=OFF -DLIBCXXABI_ENABLE_EXCEPTIONS=OFF \
    -DLIBCXX_ENABLE_FILESYSTEM=ON -DLIBCXX_ENABLE_LOCALIZATION=OFF \
    -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXXABI_INCLUDE_TESTS=OFF \
    -DLIBCXX_INCLUDE_BENCHMARKS=OFF -DLIBCXX_INCLUDE_DOCS=OFF \
    -DLIBCXXABI_INCLUDE_DOCS=OFF -DLIBCXXABI_ENABLE_ASSERTIONS=OFF
cmake --build "$root/build/cxx18-v3" -j"$JOBS"
cmake --install "$root/build/cxx18-v3"
