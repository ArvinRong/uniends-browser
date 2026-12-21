#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/install-compression-pc.py"
args=()
if test -f "$root/build/fontconfig-qnx/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/fontconfig-qnx" "$root/deps/fontconfig-2.15.0" \
  --cross-file "$root/build/cross.ini" --cross-file "$task/fontconfig-qnx.ini" --wrap-mode=nofallback --prefix /usr/local/uniends --libdir lib --buildtype release \
  -Dc_std=gnu11 -Ddoc=disabled -Dtests=disabled -Dtools=disabled -Dnls=disabled -Dcache-build=disabled
# Refuse a stale Meson configuration that would pull random.o from libcS.
config="$root/build/fontconfig-qnx/config.h"
grep -qx '#define HAVE_LRAND48 1' "$config"
grep -qx '#define HAVE_MKSTEMP 1' "$config"
if grep -Eq '^#define HAVE_RANDOM(_R)? 1$' "$config"; then
    echo 'Use a new Fontconfig build directory with the BB10 cross properties.' >&2
    exit 1
fi
