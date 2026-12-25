#!/bin/bash
# Nuvio Clean Legacy: marking a scene (shield button, holding OK). GL window (Linux, GLES2; run under Xvfb).
#   bash tests/marcar_shot.sh <dir>
set -eu
cd "$(dirname "$0")/.."
sources=()
for source in src/*.c src/dts/*.c; do [ "$source" != src/main.c ] && sources+=("$source"); done
bin="${TMPDIR:-/tmp}/nuvio-marcar-shot"
cc -DNV_SHOT_HOOKS -DNV_LINUX_DESKTOP "${sources[@]}" tests/marcar_shot.c -Isrc -o "$bin" -O1 -g \
  $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf glesv2 egl zlib) -ldl -pthread -lm \
  -Wno-deprecated-declarations 2>&1 | grep -E "error" || true
D=$(mktemp -d); trap 'rm -rf "$D" "$bin"' EXIT
mkdir -p "${1:-/tmp}"
NUVIO_DADOS="$D" NUVIO_TESTE_DIR="$D" "$bin" "${1:-/tmp}"
