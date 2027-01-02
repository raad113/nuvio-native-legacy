#!/bin/bash
# The season chosen on the show page survives a change of the season list. See tests/temporada_lista.c.
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-templista.XXXXXX"); trap 'rm -rf "$out"' EXIT
libs="sdl2 SDL2_image SDL2_ttf glesv2 egl zlib"
export F="$(pkg-config --cflags $libs) -Isrc -DNV_LINUX_DESKTOP -O0 -w" OUT="$out"
ls src/*.c src/dts/*.c | grep -v '/main\.c$\|/detail\.c$' | xargs -P "$(nproc)" -I{} sh -c '
  d=; [ {} = src/rede.c ] && d=-Drede_pedir=nv_base_rede_pedir
  cc $F $d -c {} -o "$OUT/$(echo {} | tr / _).o"'
cc $F tests/temporada_lista.c "$out"/*.o $(pkg-config --libs $libs) -lm -lpthread -ldl -o "$out/t"
NUVIO_DADOS="$out" "$out/t" 2>/dev/null | grep "^ok\|^FAIL\|all ok" ; exit "${PIPESTATUS[0]}"
