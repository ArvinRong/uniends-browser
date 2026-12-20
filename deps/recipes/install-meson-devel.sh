#!/usr/bin/env bash
# Install target headers and archives into the staging tree without making its
# path the on-device prefix for fonts, translations, XKB or GIO modules.
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
build="$root/build/${1:?Expected a build subdirectory}"
stage=$(mktemp -d "$root/build/stage.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
meson install -C "$build" --destdir "$stage" --no-rebuild --tags devel
prefix=/usr/local/uniends
test -d "$stage$prefix/lib/pkgconfig"
for pc in "$stage$prefix"/lib/pkgconfig/*.pc; do
    sed -i "s|$prefix|$root/sysroot|g" "$pc"
done
cp -a "$stage$prefix/." "$root/sysroot/"
