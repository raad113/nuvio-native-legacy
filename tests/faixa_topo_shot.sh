#!/bin/bash
# Nuvio Clean Legacy: the top band covers the poster's top edge. GL (Linux, GLES2; run under Xvfb).
#   bash tests/faixa_topo_shot.sh
set -eu
cd "$(dirname "$0")/.."
sources=()
for source in src/*.c src/dts/*.c; do [ "$source" != src/main.c ] && sources+=("$source"); done
bin="${TMPDIR:-/tmp}/nuvio-faixa-topo"
cc -DNV_LINUX_DESKTOP "${sources[@]}" tests/faixa_topo_shot.c -Isrc -o "$bin" -O1 -g \
  $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf glesv2 egl zlib) -ldl -pthread -lm \
  -Wno-deprecated-declarations 2>&1 | grep -E "error" || true
D=$(mktemp -d); trap 'rm -rf "$D" "$bin"' EXIT
NUVIO_DADOS="$D" NUVIO_TESTE_DIR="$D" "$bin"
