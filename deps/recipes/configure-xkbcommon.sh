#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-xkbcommon-qnx.py"
args=()
if test -f "$root/build/xkbcommon-qnx/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/xkbcommon-qnx" "$root/deps/libxkbcommon-1.6.0" \
  --cross-file "$root/build/cross.ini" --prefix /usr/local/uniends --libdir lib --buildtype release \
  -Dc_std=gnu11 -Denable-tools=false -Denable-x11=false -Denable-wayland=false \
  -Denable-docs=false -Denable-xkbregistry=false -Denable-bash-completion=false
