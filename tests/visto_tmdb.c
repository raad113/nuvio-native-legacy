// NUVIO CLEAN LEGACY (25/12/2026, o dono: "I watched MobLand before, but it shows in some rows without the
// watched tag"): o mesmo titulo por "tmdb:<n>", por tipo incerto e por outro catalogo mostra o mesmo selo.
//   bash tests/visto_tmdb.sh
#include "catalogo.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static CatItem item(const char *id, const char *tipo, long tmdb) {
  CatItem c; memset(&c, 0, sizeof c);
  snprintf(c.imdb, sizeof c.imdb, "%s", id); snprintf(c.tipo, sizeof c.tipo, "%s", tipo); c.tmdb = tmdb;
  return c;
}
static int v(const char *id, const char *tipo, long tmdb) { CatItem c = item(id, tipo, tmdb); return cat_visto(&c); }

int main(void) {
  cat_historico_contexto("u", 1);
  cat_historico_apelido(247718, "series", "tt31510819");
  cat_historico_apelido(155, "movie", "tt0468569");
  assert(!v("tmdb:247718", "series", 0));
  cat_historico_definir_id("tt31510819", "series", 1);
  cat_historico_definir_id("tt0468569", "movie", 1);
  assert(v("tt31510819", "series", 0) && v("tmdb:247718", "series", 247718) && v("tmdb:t247718", "series", 0));
  assert(v("tt31510819", "anime", 0) && v("tt31510819", "", 0));
  assert(v("kitsu:9", "series", 247718) && !v("kitsu:9", "series", 0));
  assert(v("tmdb:155", "movie", 155));
  assert(!v("tmdb:155", "series", 155) && !v("tmdb:247718", "movie", 0));   // o numero e por tipo
  // Marcar UM "tmdb:" nao marca os outros (antes todos dividiam a chave "tmdb")
  cat_historico_definir_id("tmdb:999", "movie", 1);
  assert(v("tmdb:999", "movie", 0) && !v("tmdb:1000", "movie", 0));
  // Desmarcado no proprio cartaz vence o apelido
  cat_historico_definir_id("tmdb:155", "movie", 0);
  assert(!v("tmdb:155", "movie", 0));
  // Outro perfil: o historico some, o apelido fica
  cat_historico_contexto("u", 2);
  assert(!v("tmdb:247718", "series", 0));
  cat_historico_definir_id("tt31510819", "series", 1);
  assert(v("tmdb:247718", "series", 0));
  // Invalidos ignorados; a tabela cheia nao trava nem estraga o que ja sabe
  cat_historico_apelido(0, "movie", "tt1"); cat_historico_apelido(5, "movie", ""); cat_historico_apelido(6, "movie", "tmdb:6");
  for (long i = 1; i < 40000; i++) { char t[16]; snprintf(t, sizeof t, "tt%07ld", i + 5000000); cat_historico_apelido(i + 300000, "movie", t); }
  assert(v("tmdb:247718", "series", 0) && !v("tmdb:339000", "movie", 0));
  puts("visto_tmdb: PASS");
  return 0;
}
