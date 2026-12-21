#!/usr/bin/env bash
# Populate external source caches. Never download the SDK or execute the builder here.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${BB10_BUILDER:?Set BB10_BUILDER}" "${BB10_GNU_SOURCES:?Set BB10_GNU_SOURCES}"
: "${BB10_SOURCES:?Set BB10_SOURCES}" "${WPE_ARCHIVE:?Set WPE_ARCHIVE}" "${BB10_CA_BUNDLE:?Set BB10_CA_BUNDLE}"
offline=0
for opt in "$@"; do
    if [[ $opt == --offline ]]; then offline=1; fi
done

# Check both cached and newly fetched data. Publish a completed file only after
# verification. All cache directories are on the Linux filesystem.
fetch() (
    set -euo pipefail
    file=$1 url=$2 expected=$3
    [[ $expected =~ ^[0-9a-f]{64}$ ]] || { echo "Missing pin for $file" >&2; exit 2; }
    if [[ -f $file ]]; then
        echo "$expected  $file" | sha256sum --check -
        exit 0
    fi
    if ((offline)); then echo "Missing offline input: $file" >&2; exit 1; fi
    mkdir -p "$(dirname "$file")"
    temp=$(mktemp -d "$(dirname "$file")/.uniends.XXXXXXXX")
    trap 'rm -f -- "$temp/raw" "$temp/data"; rmdir -- "$temp"' EXIT
    echo "Fetching $url"
    curl -fsSL --proto '=https' --retry 2 --connect-timeout 30 "$url" -o "$temp/raw"
    if [[ ${4:-} == psl ]]; then
        # The published list adds two metadata lines to the Git source.
        # Require the exact hash of the published snapshot, including its header.
        sed "/^\\/\\/ Instructions on pulling/i // VERSION: 2026-10-31_14-17-28_UTC\\n// COMMIT: $psl_commit\\n" \
            "$temp/raw" > "$temp/data"
    else
        mv "$temp/raw" "$temp/data"
    fi
    echo "$expected  $temp/data" | sha256sum --check - || { echo "Wrong SHA-256 for $file" >&2; exit 1; }
    ln "$temp/data" "$file"
)

builder_commit=4e163669c021dba5bfae88cb7fa1f5c97dca5e8c
while read -r hash name; do
    fetch "$BB10_BUILDER/$name" "https://raw.githubusercontent.com/extrowerk/bb10-gcc9/$builder_commit/$name" "$hash"
done < deps/builder.sha256
while read -r hash name; do
    case "$name" in
        autoconf-*) dir=autoconf ;;
        binutils-*) dir=binutils ;;
        gcc-*) dir="gcc/${name%.tar.xz}" ;;
        *) echo "Unknown GNU source $name" >&2; exit 2 ;;
    esac
    fetch "$BB10_GNU_SOURCES/$name" "https://ftp.gnu.org/gnu/$dir/$name" "$hash"
done < deps/gnu.sha256
read -r hash name < patches/upstream.sha256
fetch "$WPE_ARCHIVE" "https://wpewebkit.org/releases/$name" "$hash"
fetch "$BB10_CA_BUNDLE" 'https://curl.se/ca/cacert-2026-10-20.pem' \
    "$(awk '$2 == "native/assets/test-ca.pem" {print $1}' packaging/runtime.sha256)"
psl_commit=73f8cc701c084fe07d888ec552b2f0b53281a674
fetch "$BB10_SOURCES/public-suffix-list-current.dat" \
    "https://raw.githubusercontent.com/publicsuffix/list/$psl_commit/public_suffix_list.dat" \
    "$(awk '$2 == "public-suffix-list-current.dat" {print $1}' deps/sources.sha256)" psl
python3 deps/fetch.py "$BB10_SOURCES" "$@"
