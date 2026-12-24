#!/bin/bash
# Arabic and fallback fonts must not be read from disk in pieces while drawing (abrirFonteArquivo in text.c).
# The same text in 20 sizes: same pictures, hardly any read. Needs Linux with strace.
set -eu
cd "$(dirname "$0")/.."
command -v strace >/dev/null || { echo "fonte_mapa: no strace, skipped"; exit 0; }
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
{ echo '#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>'
  sed -n '/^#define FONTE_MAPA_N/,/^}/p' src/text.c
  cat <<'C'
int main(int c, char **v) {
  SDL_Color w = { 255, 255, 255, 255 };
  (void)c; TTF_Init();
  for (int s = 20; s < 40; s++) {
    TTF_Font *f = v[2][0] == '1' ? abrirFonteArquivo(v[1], s) : TTF_OpenFont(v[1], s);
    SDL_Surface *x = f ? TTF_RenderUTF8_Blended(f, "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85", w) : NULL;
    unsigned h = 0;
    if (!x) return 1;
    for (int i = 0; i < x->h * x->pitch; i++) h = h * 31 + ((unsigned char *)x->pixels)[i];
    printf("%x\n", h); SDL_FreeSurface(x); TTF_CloseFont(f);
  }
  return 0;
}
C
} > "$D/t.c"
cc -O1 -g "$D/t.c" -o "$D/t" $(pkg-config --cflags --libs sdl2 SDL2_ttf)
F=deploy/app/fonts/NotoSansArabic-Bold-Subset.ttf
"$D/t" $F 0 > "$D/a"; "$D/t" $F 1 > "$D/b"; cmp "$D/a" "$D/b"
n=$(strace -e trace=read,lseek "$D/t" $F 1 2>&1 >/dev/null | grep -cE '^(read|lseek)')
[ "$n" -lt 200 ] || { echo "fonte_mapa: $n disk operations"; exit 1; }
echo "fonte_mapa: ok ($n disk operations)"
