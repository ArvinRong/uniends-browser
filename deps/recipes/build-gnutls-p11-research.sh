#!/bin/bash
set -euo pipefail
: "${root:?Use scripts/build-deps.sh}"
python3 "$task/patch-gnutls-manual-trust.py"
prefix="$root/sysroot-p11-research"
mkdir -p "$prefix/include/p11-kit-1/p11-kit" "$prefix/lib/pkgconfig" "$root/build/gnutls-p11-research"
for header in deprecated.h iter.h p11-kit.h pin.h remote.h uri.h; do
  cp "$root/deps/p11-kit-0.25.3/p11-kit/$header" "$prefix/include/p11-kit-1/p11-kit/$header"
done
cp "$root/deps/p11-kit-0.25.3/common/pkcs11.h" "$root/deps/p11-kit-0.25.3/common/pkcs11x.h" "$prefix/include/p11-kit-1/p11-kit/"
cp "$root/build/p11-kit-qnx-research/p11-kit/libp11-kit.so.0.3.1" "$prefix/lib/"
ln -sfn libp11-kit.so.0.3.1 "$prefix/lib/libp11-kit.so.0"
ln -sfn libp11-kit.so.0 "$prefix/lib/libp11-kit.so"
cp "$root/build/p11-kit-qnx-research/meson-private/p11-kit-1.pc" "$prefix/lib/pkgconfig/"
cd "$root/build/gnutls-p11-research"
export CC="python3 $task/qnx-compiler.py c"
export AR=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ar
export RANLIB=$QNX_TARGET/bin/arm-blackberry-qnx8eabi-ranlib
export CFLAGS='-O2 -fPIC -std=gnu11'
export CPPFLAGS="-I$root/sysroot/include -DBB10_RESEARCH_MANUAL_PKCS11_ONLY=1"
export LDFLAGS="-L$prefix/lib -L$root/sysroot/lib"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$root/sysroot/lib/pkgconfig"
if ! test -f config.status; then
  "$root/deps/gnutls28-3.8.3/configure" --host=arm-blackberry-qnx8eabi --build=x86_64-pc-linux-gnu \
    --disable-shared --enable-static --disable-doc --disable-tests --disable-tools --disable-nls \
    --with-p11-kit --with-included-unistring --with-default-trust-store-pkcs11=pkcs11: \
    --prefix="$prefix/gnutls"
fi
grep -q '^#define ENABLE_PKCS11 1' config.h
if grep -q '^#define HAVE_KERN_ARND 1' config.h; then echo 'Unsupported random source selected' >&2; exit 1; fi
make -j"$JOBS" CPPFLAGS="$CPPFLAGS"
if grep -q '^#define HAVE_KERN_ARND 1' config.h; then echo 'Unexpected KERN_ARND after configure refresh' >&2; exit 1; fi
