#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-harfbuzz-qnx.py"
cmake -S "$root/deps/harfbuzz-8.3.0" -B "$root/build/harfbuzz-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-jsc-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$root/sysroot" -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF \
    -U 'HAVE_FT_*' \
    -DHB_HAVE_FREETYPE=ON -DHB_HAVE_ICU=ON -DHB_HAVE_GLIB=OFF \
    -DHB_BUILD_UTILS=OFF -DHB_BUILD_SUBSET=OFF \
    -DFREETYPE_INCLUDE_DIR_freetype2="$root/sysroot/include/freetype2" \
    -DFREETYPE_INCLUDE_DIR_ft2build="$root/sysroot/include/freetype2" \
    -DFREETYPE_LIBRARY_RELEASE="$root/sysroot/lib/libfreetype.a" \
    -DICU_INCLUDE_DIR="$root/sysroot/include" \
    -DICU_LIBRARY="$root/sysroot/lib/libsicuuc.a"
cmake --build "$root/build/harfbuzz-qnx" -j"$JOBS"
cmake --install "$root/build/harfbuzz-qnx"
