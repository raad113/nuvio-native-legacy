#!/bin/bash
# Unchanged account structure is skipped (owner, 22 Dec 2026).
set -eu
cd "$(dirname "$0")/.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
sources=()
for source in src/*.c src/dts/*.c; do [ "$source" != src/main.c ] && [ "$source" != src/sync.c ] && sources+=("$source"); done
cc "${sources[@]}" tests/sync_estrutura_igual.c -Isrc -o "$D/t" -O1 -g \
  -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
  -Wno-deprecated-declarations -Wno-macro-redefined
NUVIO_DADOS="$D" "$D/t"
