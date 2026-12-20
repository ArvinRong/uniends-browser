#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
cmake -S "$root/deps/libjpeg-turbo-2.1.5" -B "$root/build/jpeg-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_SIMD=OFF -DWITH_TURBOJPEG=OFF
cmake --build "$root/build/jpeg-qnx" --target jpeg-static -j"$JOBS"
install -m 0644 "$root/build/jpeg-qnx/libjpeg.a" "$root/sysroot/lib/"
install -m 0644 "$root/deps/libjpeg-turbo-2.1.5/jpeglib.h" "$root/deps/libjpeg-turbo-2.1.5/jerror.h" \
    "$root/deps/libjpeg-turbo-2.1.5/jmorecfg.h" "$root/build/jpeg-qnx/jconfig.h" "$root/sysroot/include/"
cmake -S "$root/deps/libxml2-2.9.14+dfsg" -B "$root/build/libxml2-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS_RELEASE='-O3 -DNDEBUG -DU_STATIC_IMPLEMENTATION' \
    -DCMAKE_INSTALL_PREFIX="$root/sysroot" -DBUILD_SHARED_LIBS=OFF \
    -DLIBXML2_WITH_ICU=ON -DLIBXML2_WITH_ICONV=OFF -DLIBXML2_WITH_LZMA=OFF \
    -DLIBXML2_WITH_PROGRAMS=OFF -DLIBXML2_WITH_PYTHON=OFF -DLIBXML2_WITH_TESTS=OFF \
    -DICU_INCLUDE_DIR="$root/sysroot/include" -DICU_UC_LIBRARY_RELEASE="$root/sysroot/lib/libsicuuc.a" \
    -DICU_I18N_LIBRARY_RELEASE="$root/sysroot/lib/libsicui18n.a" -DICU_DATA_LIBRARY_RELEASE="$root/sysroot/lib/libsicudata.a" \
    -DZLIB_INCLUDE_DIR="$root/sysroot/include" -DZLIB_LIBRARY_RELEASE="$root/sysroot/lib/libz.a"
cmake --build "$root/build/libxml2-qnx" -j"$JOBS"
cmake --install "$root/build/libxml2-qnx"
