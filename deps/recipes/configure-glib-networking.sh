#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-glib-networking-qnx.py"
args=()
if test -f "$root/build/glib-networking-qnx/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/glib-networking-qnx" "$root/deps/glib-networking-2.80.0" \
  --cross-file "$root/build/cross.ini" --prefix /usr/local/uniends --libdir lib \
  --buildtype release -Dc_std=gnu11 -Dlibproxy=disabled -Dgnome_proxy=disabled \
  -Denvironment_proxy=disabled -Dgnutls=enabled
