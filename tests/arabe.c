// Arabic films and shows in Arabic (src/arabe.c): TMDB answers are served here, no network.
#define rede_baixar teste_baixar
#include "../src/arabe.c"
#undef rede_baixar
#include <assert.h>
static int pedidos, semRede, ligado = 1;
int ajustes_titulos_arabe(void) { return ligado; }
const char *desc_chave_tmdb(void) { return "k"; }
static int reaplicou; int cat_arabe_reaplicar(void) { reaplicou++; return 0; }
char *teste_baixar(const char *u, int s) {
  (void)s; __atomic_add_fetch(&pedidos, 1, __ATOMIC_SEQ_CST);
  if (semRede) return NULL;
  assert(strstr(u, "language=ar"));
  if (strstr(u, "/find/tt001")) return strdup("{\"movie_results\":[{\"id\":7,\"title\":\"كيرة والجن\",\"original_title\":\"كيرة والجن\",\"overview\":\"قصة\\nمصرية\",\"original_language\":\"ar\"}],\"tv_results\":[]}");
  if (strstr(u, "/find/tt002")) return strdup("{\"movie_results\":[{\"id\":8,\"title\":\"طروادة\",\"original_title\":\"Troy\",\"overview\":\"نص\",\"original_language\":\"en\"}],\"tv_results\":[]}");
  if (strstr(u, "/find/tt003")) return strdup("{\"movie_results\":[],\"tv_results\":[{\"id\":9,\"name\":\"The Assassins\",\"original_name\":\"الحشاشين\",\"overview\":\"English only\",\"original_language\":\"ar\"}]}");
  if (strstr(u, "/find/")) return strdup("{\"movie_results\":[],\"tv_results\":[]}");
  if (strstr(u, "/movie/7?") || strstr(u, "/movie/55?")) return strdup("{\"id\":7,\"genres\":[{\"id\":1,\"name\":\"دراما\"},{\"id\":2,\"name\":\"حركة\"}],\"title\":\"كيرة والجن\",\"overview\":\"قصة مصرية\",\"original_language\":\"ar\",\"images\":{\"logos\":[{\"iso_639_1\":\"ar\",\"file_path\":\"/a.svg\"},{\"iso_639_1\":\"ar\",\"file_path\":\"/b.png\"}]}}");
  if (strstr(u, "/tv/9?")) return strdup("{\"id\":9,\"genres\":[],\"name\":\"The Assassins\",\"original_name\":\"الحشاشين\",\"overview\":\"\",\"original_language\":\"ar\",\"images\":{\"logos\":[]},\"translations\":{\"translations\":[{\"iso_3166_1\":\"US\",\"iso_639_1\":\"en\",\"data\":{\"overview\":\"English\"}},{\"iso_3166_1\":\"SA\",\"iso_639_1\":\"ar\",\"data\":{\"name\":\"\",\"overview\":\"\"}},{\"iso_3166_1\":\"EG\",\"iso_639_1\":\"ar\",\"data\":{\"name\":\"\",\"overview\":\"قصة من مصر\"}}]}}");
  return NULL;
}
static CatItem *item(const char *id, const char *tipo) {
  CatItem *c = calloc(1, sizeof *c);
  snprintf(c->imdb, sizeof c->imdb, "%s", id); snprintf(c->tipo, sizeof c->tipo, "%s", tipo);
  strcpy(c->titulo, "Old name"); strcpy(c->sinopse, "Old story"); strcpy(c->genero, "Film  \xc2\xb7  Drama"); strcpy(c->logo, "https://x/logo.png");
  strcpy(c->logoIdioma, "en"); strcpy(c->logoIdiomaUrl, c->logo);
  return c;
}
int main(void) {
  char dir[] = "/tmp/arabeXXXXXX"; assert(mkdtemp(dir)); setenv("NV_T_DIR", dir, 1);
  CatItem *a = item("tt001:1:2", "movie"), *b = item("tt002", "movie"), *c = item("tt003", "series"), *t = item("tmdb:55", "movie"), *x = item("tt004", "movie"), *e = item("elcinema:5", "movie");
  assert(!arabe_aplicar(a) && !arabe_logo(a));
  arabe_resolver(a->imdb, a->tipo); assert(pedidos == 2 && reaplicou == 1);
  assert(arabe_aplicar(a) && !strcmp(a->titulo, "كيرة والجن") && !strcmp(a->sinopse, "قصة مصرية"));
  assert(!strcmp(a->genero, "Film  \xc2\xb7  دراما  \xc2\xb7  حركة") && !strcmp(a->logo, "https://image.tmdb.org/t/p/w500/b.png") && !a->logoIdiomaUrl[0]);
  assert(arabe_logo(a) == 2 && !arabe_aplicar(a));                               // the second time nothing changes
  arabe_resolver(b->imdb, b->tipo); assert(pedidos == 3 && !arabe_aplicar(b) && !strcmp(b->titulo, "Old name") && !arabe_logo(b));
  arabe_resolver(b->imdb, b->tipo); assert(pedidos == 3);                        // "not Arabic" is remembered
  arabe_resolver(c->imdb, c->tipo); assert(arabe_aplicar(c) && !strcmp(c->titulo, "الحشاشين") && !strcmp(c->sinopse, "قصة من مصر"));
  assert(!c->logo[0] && arabe_logo(c) == 1 && !strcmp(arabe_lingua("tt003", "series", "en-US"), "ar") && !strcmp(arabe_lingua("tt002", "movie", "en-US"), "en-US"));
  arabe_resolver(t->imdb, t->tipo); assert(arabe_aplicar(t) && !strcmp(t->titulo, "كيرة والجن"));
  { int p = pedidos; arabe_resolver(e->imdb, e->tipo); assert(p == pedidos && !arabe_aplicar(e)); }
  semRede = 1; arabe_resolver(x->imdb, x->tipo); { int p = pedidos; arabe_resolver(x->imdb, x->tipo); assert(p == pedidos); } semRede = 0;
  ligado = 0; { CatItem *z = item("tt001", "movie"); assert(!arabe_aplicar(z) && !strcmp(arabe_lingua("tt001", "movie", "en"), "en")); } ligado = 1;
  // a list entry of TMDB
  { const char *j = "{\"title\":\"Kira & El Gin\",\"original_title\":\"كيرة والجن\",\"original_language\":\"ar\"}"; char d[40] = "Kira & El Gin";
    assert(arabe_titulo_tmdb(j, j + strlen(j), d, sizeof d) && !strcmp(d, "كيرة والجن"));
    j = "{\"title\":\"Troy\",\"original_title\":\"Troy\",\"original_language\":\"en\"}"; strcpy(d, "Troy"); assert(!arabe_titulo_tmdb(j, j + strlen(j), d, sizeof d)); }
  // the file: everything known comes back without a request
  gravarDisco(); memset(balde, 0, sizeof balde); nTab = 0; lido = 0; pedidos = 0;
  { CatItem *z = item("tt001", "movie"); arabe_resolver("tt001", "movie"); assert(!pedidos && arabe_aplicar(z) && !strcmp(z->sinopse, "قصة مصرية") && arabe_logo(z) == 2); }
  arabe_resolver("tt002", "movie"); assert(!pedidos);
  // the background list: 3 new titles
  { CatItem *v = calloc(3, sizeof *v); for (int i = 0; i < 3; i++) { snprintf(v[i].imdb, 20, "tt05%d", i); strcpy(v[i].tipo, "movie"); }
    arabe_pedir_lote(v, 3); for (int i = 0; i < 80 && vivo; i++) SDL_Delay(100); assert(!vivo && pedidos == 3); arabe_pedir_lote(v, 3); assert(!vivo); }
  // full table: never overruns, the Arabic ones stay
  for (int i = 0; i < AR_MAX + 10; i++) { char k[28]; snprintf(k, sizeof k, "tt9%06d", i); pthread_mutex_lock(&trava); if (!achar(k)) novo(k, 0); pthread_mutex_unlock(&trava); }
  assert(nTab <= AR_MAX && !strcmp(arabe_lingua("tt001", "movie", "en"), "ar"));
  puts("arabe: ok"); return 0;
}
