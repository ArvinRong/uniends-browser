#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
bash "$task/configure-libsoup.sh"
ninja -C "$root/build/libsoup-qnx" libsoup/libsoup-3.0.a -j"$JOBS"
meson install -C "$root/build/libsoup-qnx" --no-rebuild --tags devel
bash "$task/configure-xkbcommon.sh"
ninja -C "$root/build/xkbcommon-qnx" libxkbcommon.a -j"$JOBS"
meson install -C "$root/build/xkbcommon-qnx" --no-rebuild --tags devel
bash "$task/configure-epoxy.sh"
ninja -C "$root/build/epoxy-qnx" -j"$JOBS"
meson install -C "$root/build/epoxy-qnx" --no-rebuild --tags devel
bash "$task/configure-glib-networking.sh"
ninja -C "$root/build/glib-networking-qnx" tls/gnutls/libgiognutls.a tls/base/libtlsbase.a -j"$JOBS"
