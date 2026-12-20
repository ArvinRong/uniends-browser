#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/install-compression-pc.py"
args=()
if test -f "$root/build/fontconfig-qnx/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/fontconfig-qnx" "$root/deps/fontconfig-2.15.0" \
  --cross-file "$root/build/cross.ini" --wrap-mode=nofallback --prefix /usr/local/uniends --libdir lib --buildtype release \
  -Dc_std=gnu11 -Ddoc=disabled -Dtests=disabled -Dtools=disabled -Dnls=disabled -Dcache-build=disabled
