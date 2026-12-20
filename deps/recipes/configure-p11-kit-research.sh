#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
export PATH="$root/build/host-tasn1/src:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
test -x "$root/build/host-tasn1/src/asn1Parser"
python3 "$task/patch-p11-kit-qnx.py"
args=()
if test -f "$root/build/p11-kit-qnx-research/meson-private/coredata.dat"; then args+=(--reconfigure); fi
meson setup "${args[@]}" "$root/build/p11-kit-qnx-research" "$root/deps/p11-kit-0.25.3" \
  --cross-file "$root/build/cross.ini" --wrap-mode=nofallback \
  --prefix "$root/sysroot-p11-research" --libdir lib --buildtype release \
  -Dtrust_module=enabled -Dlibffi=enabled -Dsystemd=disabled -Dbash_completion=disabled \
  -Dtest=false -Dnls=false -Dgtk_doc=false -Dman=false \
  -Dtrust_paths=/usr/share/ca-certificates
