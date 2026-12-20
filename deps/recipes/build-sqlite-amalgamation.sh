#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
mkdir -p "$root/build/sqlite-hostgen"
cd "$root/build/sqlite-hostgen"
if ! test -f Makefile; then
    "$root/deps/sqlite3-3.45.1/configure" --disable-shared --enable-static --disable-readline
fi
make -j"$JOBS" sqlite3.c sqlite3.h
