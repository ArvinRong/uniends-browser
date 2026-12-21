#!/usr/bin/env bash
set -euo pipefail
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export repo=$(cd "$(dirname "$0")/.." && pwd)
export task="$repo/deps/recipes"
export root=${BB10_DEPS:?Set BB10_DEPS to a new, dedicated directory}
export JOBS=${JOBS:-4}
source "$repo/scripts/qnx-env.sh"
python3 "$repo/deps/recipes/prepare-c-headers.py"
for dir in "$BB10_TOOLCHAIN" "$repo" "$root"; do
    [[ "$dir" =~ ^/[a-zA-Z0-9._/-]+$ && "$dir" != / ]] || { echo "Use a simple absolute path: $dir" >&2; exit 2; }
done
if [[ ! -e "$root/.uniends-deps" ]]; then
    mkdir -p "$root"
    [[ -z $(ls -A "$root") ]] || { echo "Refusing to overwrite existing dependencies" >&2; exit 2; }
    touch "$root/.uniends-deps"
fi
exec 9>"$root/.lock"
flock -n 9 || { echo 'A dependency build is already using this prefix' >&2; exit 2; }
mkdir -p "$root"/{build,sysroot/include,sysroot/lib/pkgconfig,logs,completed}
sed -e "s|@ROOT@|$root|g" -e "s|@QNX@|$QNX_TARGET|g" -e "s|@TASK@|$task|g" \
    "$task/qnx-glib-cross.ini" > "$root/build/cross.ini"
step() {
    local name=$1
    shift
    if [[ -e "$root/completed/$name" ]]; then return; fi
    echo "Building $name"
    (set -e; "$@") >"$root/logs/$name.log" 2>&1
    touch "$root/completed/$name"
}
trap 'echo "See $root/logs for the failed step" >&2' ERR
step sources python3 "$repo/deps/unpack.py"
runtime() {
    cmake -S "$task" -B "$root/build/runtime-probe" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/qnx-modern-toolchain.cmake" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$root/build/runtime-probe" -j"$JOBS"
}
host_tasn1() {
    mkdir -p "$root/build/host-tasn1"
    cd "$root/build/host-tasn1"
    "$root/deps/libtasn1-6-4.19.0/configure" --disable-doc --disable-shared --enable-static
    make -j"$JOBS"
}
step cxx-runtime bash "$task/build-cxx-runtime.sh"
step aeabi runtime
for name in sqlite-amalgamation sqlite-target icu brotli images expat freetype harfbuzz \
            pcre2 libffi gpg-error gcrypt gmp nettle tasn1 unistring libidn2 \
            nghttp2 webp webcore-libs libpsl; do
    step "$name" bash "$task/build-$name.sh"
done
build_platform() {
    for name in glib fontconfig; do
        # A prefix built before the shared-libc change needs all three steps again.
        local version=$name
        if [[ $name = fontconfig ]]; then
            version="fontconfig-$(cat "$task/configure-fontconfig.sh" "$task/fontconfig-qnx.ini" | sha256sum | cut -c1-16)"
        fi
        step "$version-config" bash "$task/configure-$name.sh"
        targets=()
        if [[ $name = glib ]]; then
            # The runtime needs static libraries and headers, not target-side CLI utilities.
            targets=(glib/libglib-2.0.a gobject/libgobject-2.0.a gmodule/libgmodule-2.0.a
                     gthread/libgthread-2.0.a gio/libgio-2.0.a girepository/libgirepository-2.0.a)
        fi
        step "$version" ninja -C "$root/build/$name-qnx" -j"$JOBS" "${targets[@]}"
        step "$version-install" bash "$task/install-meson-devel.sh" "$name-qnx"
    done
    step glib-headers python3 "$repo/deps/adjust-headers.py" glib "$root/sysroot/include"
    step host-tasn1 host_tasn1
    step p11-config bash "$task/configure-p11-kit-research.sh"
    step p11 ninja -C "$root/build/p11-kit-qnx-research" -j"$JOBS" p11-kit/libp11-kit.so.0.3.1 trust/p11-kit-trust.so
}
step gnutls bash "$task/build-gnutls.sh"
build_platform
step pkcs11 bash "$task/build-gnutls-p11-research.sh"
step webcore bash "$task/build-webcore-dependencies.sh"
echo "Finished $root"
