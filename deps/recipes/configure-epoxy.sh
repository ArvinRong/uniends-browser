#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-epoxy-qnx.py"
args=()
if test -f "$root/build/epoxy-qnx/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/epoxy-qnx" "$root/deps/libepoxy-1.5.10" \
  --cross-file "$root/build/cross.ini" --prefix "$root/sysroot" --libdir lib --buildtype release \
  -Dc_std=gnu11 -Dglx=no -Degl=yes -Dx11=false -Dtests=false
