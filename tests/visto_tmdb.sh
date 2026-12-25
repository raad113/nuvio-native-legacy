#!/bin/bash
# O selo de visto por qualquer id do titulo ("tmdb:<n>", tipo incerto, outro catalogo). So src/catalogo.c.
#   bash tests/visto_tmdb.sh
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-visto-tmdb.XXXXXX")
trap 'rm -rf "$dir"' EXIT
cc ${NUVIO_CFLAGS:-} src/catalogo.c tests/visto_tmdb.c -Isrc -o "$dir/teste" -O1 -g \
  -w -Wno-deprecated-declarations -Wno-macro-redefined \
  -ffunction-sections -fdata-sections -Wl,--gc-sections -lpthread
"$dir/teste"
