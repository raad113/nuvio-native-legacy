#!/bin/bash
# O Trakt nao e perguntado de novo por series que ja responderam.
#   bash tests/trakt_cw_memoria.sh
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-traktmem.XXXXXX")
trap 'rm -rf "$dir"' EXIT
case "$(uname -s)" in
  Darwin) flags="-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wl,-dead_strip" ;;
  *) flags="-ffunction-sections -fdata-sections -Wl,--gc-sections -lm" ;;
esac
cc src/trakt.c src/metaep.c tests/stub_fichameta.c tests/stub_agenda.c src/js.c src/metaprov.c \
  tests/trakt_cw_memoria.c -Isrc -o "$dir/teste" -O1 -g -Wall -Wextra $flags -lpthread
"$dir/teste"
"$dir/teste" disco
