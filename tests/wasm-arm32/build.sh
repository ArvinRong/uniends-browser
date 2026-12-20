#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
flags=(--target=wasm32 -nostdlib -O2 -fno-delete-null-pointer-checks -Wl,--no-entry,--export-memory)
clang-18 "${flags[@]}" -Wl,--initial-memory=131072,--max-memory=262144 sample.c -o sample.wasm
clang-18 "${flags[@]}" -mtail-call tail-relay.c -o tail-relay.wasm
