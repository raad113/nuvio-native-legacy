// Nuvio Clean Legacy: folder lists as Home rows, the text core (src/colfixas.c).   bash tests/colfixas.sh
#include "../src/colfixas.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  ColFixa v[4] = { { "disc-top25", 0, "series", "Top 25 Shows" }, { "disc-trend", 1, "movie", "Trending · Movies" } }, r[8];
  char t[2048], id[128], ch[192], pasta[96]; int fonte;
  assert(colfixa_texto(v, 2, t, sizeof t) > 0 && colfixa_ler_texto(t, r, 8) == 2);
  assert(!strcmp(r[0].pasta, "disc-top25") && r[1].fonte == 1 && !strcmp(r[1].tipo, "movie") && !strcmp(r[1].titulo, "Trending · Movies"));
  assert(colfixa_texto(v, 2, t, 40) == -1);
  assert(colfixa_ler_texto("# x\nbad line\na\t0\tanime\tX\nb\t-1\tmovie\tY\nc\t2\tseries\tZ\n", r, 8) == 1 && !strcmp(r[0].pasta, "c"));
  colfixa_id(&v[1], id, sizeof id); colfixa_chave(&v[1], ch, sizeof ch);
  assert(!strcmp(id, "disc-trend~1") && !strcmp(ch, "nvcolfix_movie_disc-trend~1"));
  assert(colfixa_id_ler(id, pasta, sizeof pasta, &fonte) && !strcmp(pasta, "disc-trend") && fonte == 1);
  assert(colfixa_id_ler("a~b~3", pasta, sizeof pasta, &fonte) && !strcmp(pasta, "a~b") && fonte == 3);
  assert(!colfixa_id_ler("nofonte", pasta, sizeof pasta, &fonte) && !colfixa_id_ler("~2", pasta, sizeof pasta, &fonte) && !colfixa_id_ler("x~", pasta, sizeof pasta, &fonte));
  printf("ok: colfixas (core)\n");
  return 0;
}
