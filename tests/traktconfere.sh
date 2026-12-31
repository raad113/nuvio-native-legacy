#!/bin/bash
# See tests/traktconfere.c. Linux (ld --wrap, xvfb-run).
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-traktconfere.XXXXXX")
trap 'rm -rf "$work"' EXIT
P="sdl2 SDL2_image SDL2_ttf glesv2 egl zlib"
fontes=(); for f in src/*.c src/dts/*.c; do case "$f" in src/main.c|src/ajustes.c) ;; *) fontes+=("$f");; esac; done
if [ -n "${OBJ:-}" ]; then fontes=($(ls "$OBJ"/src_*.o | grep -v "src_main.c.o\|src_ajustes.c.o")); fi
cc "${fontes[@]}" tests/traktconfere.c $(pkg-config --cflags $P) -DAJUSTES_TESTE -DNV_SHOT_HOOKS -DNV_LINUX_DESKTOP -Isrc -Itests -O1 -g -w \
  -Wl,--wrap=rede_baixar_st_retry $(pkg-config --libs $P) -ldl -pthread -lm -o "$work/t"
NUVIO_DADOS="$work" xvfb-run -a -s "-screen 0 1920x1080x24" "$work/t" "$@"
