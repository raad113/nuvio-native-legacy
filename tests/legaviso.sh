#!/bin/bash
# See tests/legaviso.c. Linux (ld --wrap).
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-legaviso.XXXXXX")
trap 'rm -rf "$work"' EXIT
P="sdl2 SDL2_image SDL2_ttf glesv2 egl zlib"
fontes=(); for f in src/*.c src/dts/*.c; do [ "$f" = src/main.c ] || fontes+=("$f"); done
W=-Wl; for s in video_duracao player_aberto player_toast_ex rede_baixar_bin; do W="$W,--wrap=$s"; done
if [ -n "${OBJ:-}" ]; then fontes=($(ls "$OBJ"/src_*.o | grep -v src_main.c.o)); fi
cc "${fontes[@]}" tests/legaviso.c $(pkg-config --cflags $P) -DNV_SHOT_HOOKS -DNV_LINUX_DESKTOP -Isrc -O1 -g -w $W \
  $(pkg-config --libs $P) -ldl -pthread -lm -o "$work/t"
NUVIO_DADOS="$work" SDL_VIDEODRIVER=dummy "$work/t"
