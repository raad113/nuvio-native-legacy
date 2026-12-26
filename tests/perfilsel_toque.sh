#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-perfilsel-toque.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-O1 -g -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2
       -ffunction-sections -fdata-sections $([ "$(uname)" = Darwin ] && echo -Wl,-dead_strip || echo -Wl,--gc-sections) -pthread -Wno-deprecated-declarations)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" tests/perfilsel_toque.c $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf glesv2 2>/dev/null) -lm -o "$dir/teste"
"$dir/teste"
