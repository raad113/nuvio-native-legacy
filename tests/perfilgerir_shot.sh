#!/bin/bash
# bash tests/perfilgerir_shot.sh [dir for the captures] [language number]
set -u
cd "$(dirname "$0")/.."
O=${NV_OBJ:-$(mktemp -d)}; S=${1:-$O}; D=$(mktemp -d); mkdir -p "$S" "$O"
F="-DNV_SHOT_HOOKS -DNV_LINUX_DESKTOP -Isrc $(pkg-config --cflags sdl2 SDL2_image SDL2_ttf glesv2 egl zlib) -O1 -g -w"
for f in $(ls src/*.c src/dts/*.c | grep -v '^src/main.c'); do
  o=$O/$(echo "$f" | tr / _).o; [ "$o" -nt "$f" ] && [ "$o" -nt src/idioma_tab.h ] || echo "$f $o"
done | xargs -r -P8 -L1 sh -c "cc $F -c \$0 -o \$1"
X=$(mktemp -d)
for f in perfis perfilgerir perfilsel; do   # these three talk to the made-up account
  objcopy --redefine-sym sessao_rpc=falsa_rpc --redefine-sym nuvem_rpc_com=falsa_nuvem \
    --redefine-sym sessao_identidade_local_copiar=falsa_identidade "$O/src_$f.c.o" "$X/$f.o"
done
cc $F tests/perfilgerir_shot.c "$X"/*.o $(ls "$O"/src_*.o | grep -vE '/src_(perfis|perfilgerir|perfilsel)\.c\.o') -o "$X/shot" \
  $(pkg-config --libs sdl2 SDL2_image SDL2_ttf glesv2 egl zlib) -ldl -pthread -lm || exit 1
NUVIO_DADOS=$D NUVIO_TESTE_DIR=$D timeout 240 xvfb-run -a "$X/shot" "$S" ${2:-} 2>&1
r=$?; rm -rf "$X" "$D"; exit $r
