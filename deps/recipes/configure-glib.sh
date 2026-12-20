#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-glib-qnx.py"
args=()
if test -f "$root/build/glib-qnx/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/glib-qnx" "$root/deps/glib2.0-2.80.0" --cross-file "$root/build/cross.ini" \
    --prefix /usr/local/uniends --libdir lib --buildtype release \
    -Dc_std=gnu11 \
    -Dtests=false -Dintrospection=disabled -Ddocumentation=false -Dnls=disabled \
    -Dlibmount=disabled -Dselinux=disabled -Dxattr=false -Dlibelf=disabled -Dman-pages=disabled
meson configure "$root/build/glib-qnx" -Dc_std=gnu11
