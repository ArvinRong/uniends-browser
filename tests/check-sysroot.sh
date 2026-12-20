#!/usr/bin/env bash
# Run after build-deps.sh. Only cross-compile and inspect, never run ARM files.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/qnx-env.sh
root=${BB10_DEPS:?Set BB10_DEPS}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

[[ $("$QNX_BIN/$QNX_ABI-gcc" -dumpmachine) == "$QNX_ABI" ]]
printf 'int main(void) { return 0; }\n' > "$tmp/link.c"
"$QNX_BIN/$QNX_ABI-gcc" "$tmp/link.c" -o "$tmp/qnx-c"
cat > "$tmp/link.cpp" <<'CPP'
#include <cstdio>
#include <cmath>
#include <string>
#include <sys/sysmacros.h>
#define GETTEXT_PACKAGE "smoke"
#include <glib/gi18n-lib.h>
struct Version {
    int major() const { return 1; }
    int minor() const { return 0; }
};
int main() {
    char out[32];
    Version v;
    std::snprintf(out, sizeof out, "%d.%d", v.major(), v.minor());
    return std::string(out) == "1.0" ? 0 : 1;
}
CPP
python3 deps/recipes/qnx-compiler.py c++ -std=c++23 -fno-exceptions \
    -I"$root/sysroot/include" -I"$root/sysroot/include/glib-2.0" \
    -I"$root/sysroot/lib/glib-2.0/include" "$tmp/link.cpp" -o "$tmp/qnx-cpp"
for exe in "$tmp/qnx-c" "$tmp/qnx-cpp"; do
    readelf -lW "$exe" | grep -F '/usr/lib/ldqnx.so.2'
    readelf -hW "$exe" | grep -E 'Machine: +ARM$'
done

grep -Fx '#define ENABLE_PKCS11 1' "$root/build/gnutls-p11-research/config.h"
for variant in gnutls-qnx gnutls-p11-research; do
    grep -Fx '/* #undef HAVE_KERN_ARND */' "$root/build/$variant/config.h"
done
echo 'QNX compiler, C++ headers, ARM links and TLS configuration passed'
