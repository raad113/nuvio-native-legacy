#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
flags=(-O2 -g -std=gnu11 -DFIL_TESTE -Isrc -pthread -Wall -Wextra -Wno-misleading-indentation)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
bin="$(mktemp "${TMPDIR:-/tmp}/nuvio-colecoes-igual.XXXXXXXX")"
dir="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-colecoes-igual-dir.XXXXXXXX")"
trap 'rm -rf "$dir" "$bin"' EXIT
cc "${flags[@]}" src/colfileiras.c src/colecoes.c src/fileiras.c src/catordem.c src/js.c src/redeurl.c tests/colecoes_igual.c -o "$bin"
NV_T_DIR="$dir" "$bin"
