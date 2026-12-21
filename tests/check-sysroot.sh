#!/usr/bin/env bash
# Run after build-deps.sh. Only cross-compile and inspect, never run ARM files.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/qnx-env.sh
root=${BB10_DEPS:?Set BB10_DEPS}
python3 deps/recipes/prepare-c-headers.py
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

[[ $("$QNX_BIN/$QNX_ABI-gcc" -dumpmachine) == "$QNX_ABI" ]]
printf 'int main(void) { return 0; }\n' > "$tmp/link.c"
"$QNX_BIN/$QNX_ABI-gcc" "$tmp/link.c" -o "$tmp/qnx-c"
# Compile both include orders so a nested header cannot mask missing types.
cat > "$tmp/headers.cpp" <<'CPP'
#ifdef FIRST_TYPES
#include <sys/types.h>
#include <string.h>
#else
#include <sys/sysmacros.h>
#include <strings.h>
#endif
#include <sys/types.h>
#include <sys/sysmacros.h>
#include <string.h>
#include <strings.h>
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cmath>
#include <cwchar>
#include <locale.h>
#include <atomic>
#include <filesystem>
#include <thread>
static_assert(alignof(std::max_align_t) == 8);
static_assert(sizeof(void*) == 4 && UINT32_MAX == UINT32_C(4294967295));
static_assert(major(makedev(0, 3, 5)) == 3 && minor(makedev(0, 3, 5)) == 5);
struct Device { int major() const; int minor() const; };
double check(const char* s, const wchar_t* w) {
    return std::log2(std::cos(double(strnlen(s, 4)))) + wcstold(w, nullptr) + wcstof(w, nullptr);
}
CPP
for first in FIRST_TYPES FIRST_MACROS; do
    python3 deps/recipes/qnx-compiler.py c++ -std=c++23 -fno-exceptions \
        -D"$first" -fsyntax-only "$tmp/headers.cpp"
done
cat > "$tmp/headers.c" <<'C'
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <sys/types.h>
#include <sys/sysmacros.h>
_Static_assert(_Alignof(max_align_t) == 8, "ARM alignment");
int probe(dev_t dev) { return major(dev) + minor(dev); }
C
python3 deps/recipes/qnx-compiler.py c -std=c11 -fsyntax-only "$tmp/headers.c"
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
    grep -q -- '--disable-cxx' "$root/build/$variant/config.status"
    grep -Fx '/* #undef HAVE_KERN_ARND */' "$root/build/$variant/config.h"
done
echo 'QNX compiler, C++ headers, ARM links and TLS configuration passed'
