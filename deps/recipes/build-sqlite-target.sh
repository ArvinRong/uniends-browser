#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
cmake -S "$task/sqlite-target" -B "$root/build/sqlite-qnx" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build "$root/build/sqlite-qnx" -j"$JOBS"
install -m 0644 "$root/build/sqlite-qnx/libsqlite3.a" "$root/sysroot/lib/"
install -m 0644 "$root/build/sqlite-hostgen/sqlite3.h" "$root/sysroot/include/"
