#!/usr/bin/env bash
# Build native Linux tests only. Each run gets its own databases.
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc=${CC:-cc}
flags=(-std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer
    -I../src -I../src/browser-shell)
if [[ -n ${SQLITE_INCLUDE:-} ]]; then flags+=("-I$SQLITE_INCLUDE"); fi
read -ra glib <<< "$(pkg-config --cflags --libs glib-2.0)"
for unit in address-input tab-list script-dialog clipboard ime-offsets ime-key-ledger; do
    "$cc" "${flags[@]}" "$unit-host-test.c" "../src/bb10-$unit.c" "${glib[@]}" -o "$tmp/$unit"
    "$tmp/$unit"
done
"$cc" "${flags[@]}" ime-session-host-test.c ../src/bb10-ime-{session-registry,dispatch,editor-snapshot}.c "${glib[@]}" -o "$tmp/ime-session"
"$tmp/ime-session"
shell=../src/browser-shell
"$cc" "${flags[@]}" test-browser-shell-action-policy.c -o "$tmp/policy"
"$tmp/policy"
sources=()
for unit in browser-store browser-library browser-library-panel-model; do
    sources+=("$shell/$unit.c")
    "$cc" "${flags[@]}" "test-$unit.c" "${sources[@]}" -l:libsqlite3.so.0 -o "$tmp/$unit"
done
"$tmp/browser-store" "$tmp"/{store,foreign,future,trigger,weak}.db
"$tmp/browser-library" "$tmp/library.db"
"$tmp/browser-library-panel-model" "$tmp/panel.db"
"$cc" "${flags[@]}" trackpad-host-test.c -o "$tmp/trackpad"
"$tmp/trackpad"
echo '12 host test programs passed'
