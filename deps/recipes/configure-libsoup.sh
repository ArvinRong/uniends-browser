#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
args=()
if test -f "$root/build/libsoup-qnx/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/libsoup-qnx" "$root/deps/libsoup3-3.4.4" \
  --cross-file "$root/build/cross.ini" --prefix /usr/local/uniends --libdir lib \
  --buildtype release -Dc_std=gnu11 -Dtests=false -Ddocs=disabled -Dintrospection=disabled \
  -Dvapi=disabled -Dgssapi=disabled -Dntlm=disabled -Dsysprof=disabled -Dtls_check=false
