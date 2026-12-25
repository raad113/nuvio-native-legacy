// NUVIO CLEAN LEGACY (21/12/2026): cada refazagem do Continuar repetia um GET por serie vista (166 na
// conta do dono) ate o Trakt parar de responder, e a fileira saia sem as series dele. Aqui: a segunda
// volta nao pergunta de novo, o disco vale no arranque, episodio novo pela Agenda pergunta, e a falha
// e dita como "em parte". Rede falsa.
#include "trakt.h"
#include "agenda.h"
#include <time.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned int SDL_GetTicks(void) { return 0; }
void marco(const char *m) { (void)m; }

static int pedidos, semRede;
static int num(const char *u) { const char *p = strstr(u, "tt50"); return p ? atoi(p + 4) : -1; }
char *rede_baixar_com(const char *url, int s, const char *const *cab) {
  (void)s; (void)cab;
  if (strstr(url, "/sync/playback") || strstr(url, "/sync/history")) return strdup("[]");
  if (strstr(url, "/sync/last_activities")) return strdup("{\"movies\":{\"watched_at\":\"x\"}}");
  if (strstr(url, "/progress/watched")) {
    __atomic_add_fetch(&pedidos, 1, __ATOMIC_RELAXED);
    if (semRede) return NULL;
    // MobLand: tudo o que foi ao ar foi visto e o proximo (T3E1) so esta anunciado
    if (num(url) == 4) return strdup("{\"aired\":20,\"completed\":20,\"seasons\":[],\"next_episode\":{\"season\":3,\"number\":1,\"title\":\"x\"}}");
    if (num(url) % 2) return strdup("{\"aired\":3,\"completed\":3,\"next_episode\":null,\"seasons\":[]}");
    return strdup("{\"aired\":5,\"completed\":1,\"seasons\":[],\"next_episode\":{\"season\":1,\"number\":2,\"title\":\"x\"}}");
  }
  return NULL;
}
static char *disco;
char *dados_ler(const char *n) { (void)n; return disco ? strdup(disco) : NULL; }
int dados_gravar_leve(const char *n, const char *c) { assert(!strcmp(n, "traktprox.txt")); free(disco); disco = strdup(c); return 1; }
int agenda_registro_em(const char *id, AgItem *d) {   // tt5000001: episodio saiu hoje
  if (strcmp(id, "tt5000001")) return 0;
  memset(d, 0, sizeof *d); strcpy(d->dataUlt, "2026-12-21"); return 1;
}
int agenda_dias(const char *d) { (void)d; return 0; }
char *rede_baixar(const char *url, int s) {
  (void)s;
  if (strstr(url, "/meta/")) {
    // #595: Trakt confirms E2; an unavailable/stale metadata service must
    // neither remove it nor silently advance it to E3.
    if (strstr(url, "tt2000002")) {
      const char *mode = getenv("TRAKT_META");
      if (mode && !strcmp(mode, "missing")) return NULL;
      if (mode && !strcmp(mode, "stale"))
        return strdup("{\"name\":\"So Trakt\",\"videos\":[{\"season\":1,\"episode\":3}]}");
    }
    const char *t = strchr(strstr(url, "/meta/") + 6, '/');
    char id[24] = "", *o = malloc(600);
    if (t) snprintf(id, sizeof id, "%.9s", t + 1);
    snprintf(o, 600, "{\"imdbRating\":\"7.9\",\"name\":\"x\",\"description\":\"d\",\"runtime\":\"40 min\","
      "\"videos\":[{\"id\":\"%s:1:2\",\"season\":1,\"episode\":2,\"name\":\"e\",\"released\":\"2026-01-01T00:00:00.000Z\"}]}", id);
    return o;
  }
  return NULL;
}
char *rede_apagar(const char *url, int s, const char *const *cab, int *st) {
  (void)url; (void)s; (void)cab; if (st) *st = 204; return strdup("");
}
void rede_avisar_401(void (*cb)(const char *)) { (void)cb; }
char *rede_baixar_st(const char *u, int s, const char *const *c, int *st) {
  (void)s; (void)c;
  if (st) *st = 200;
  if (strstr(u, "/sync/watched/shows")) {
    char *r;
    if (semRede) { if (st) *st = 429; return NULL; }
    if (!strstr(u, "page=1&")) return strdup("[]");
    r = calloc(1, 166 * 200);
    strcat(r, "[");
    for (int i = 0; i < 166; i++) {
      char item[200];
      snprintf(item, sizeof item, "%s{\"last_watched_at\":\"2026-02-10T10:%02d:%02d.000Z\",\"show\":{\"ids\":{\"imdb\":\"tt50%05d\",\"tmdb\":%d}}}",
               i ? "," : "", i / 60, i % 60, i, 1000 + i);
      strcat(r, item);
    }
    strcat(r, "]");
    return r;
  }
  if (strstr(u, "/sync/watched/movies"))
    return strdup(strstr(u, "page=1&") ? "[{\"plays\":1,\"movie\":{\"ids\":{\"trakt\":9,\"imdb\":\"tt0468569\",\"tmdb\":155}}}]" : "[]");
  if (st) *st = 0;
  return NULL;
}
int cwo_conta_a_seguir(const char *id) { (void)id; return 0; }
void cwo_conta_trocar(const char *a, const char *b) { (void)a; (void)b; }
void cwo_marcar_estreia(const char *id, long long ms) { (void)id; (void)ms; }
int cwo_virada_aceita(long long e, long long a) { (void)e; (void)a; return 1; }
int ajustes_tmdb_cw(void) { return 0; }
const char *ajustes_tmdb_idioma(void) { return "en-US"; }
const char *desc_chave_tmdb(void) { return ""; }
const char *desc_tmdb_idioma(void) { return "en"; }
const char *i18n(const char *s) { return s; }
static int proximo = 1;
int ajustes_cw_proximo(void) { return proximo; }

unsigned long long cat_historico_geracao(void) { return 1; }
static char marcados[256][24];
static int marcadoVisto[256], nMarcados;
static int apSerie, apFilme;   // os pares TMDB -> IMDb que o Trakt mandou
void cat_historico_apelido(long tmdb, const char *tipo, const char *imdb) {
  if (tmdb == 1004 && !strcmp(tipo, "series") && !strcmp(imdb, "tt5000004")) apSerie = 1;
  if (tmdb == 155 && !strcmp(tipo, "movie") && !strcmp(imdb, "tt0468569")) apFilme = 1;
}
int cat_historico_definir_se_geracao(const char *id, const char *tipo, int visto,
                                     unsigned long long g) {
  (void)g;
  if (tipo && !strcmp(tipo, "series") && nMarcados < 256) {
    snprintf(marcados[nMarcados], sizeof marcados[0], "%s", id);
    marcadoVisto[nMarcados++] = visto;
  }
  return 1;
}
static int marca(const char *id) {   // -1 nunca escrito, senao 0/1 (ultima escrita)
  int i, r = -1;
  for (i = 0; i < nMarcados; i++) if (!strcmp(marcados[i], id)) r = marcadoVisto[i];
  return r;
}

int main(int argc, char **argv) {
  static CatItem v[40];
  int n;
  if (argc > 1) {   // "disco": arranque com as respostas de 2 h atras, 1 e 3 "sem proximo", 2 com
    long long h = (long long)time(NULL) - 7200, dia = 1770717600LL;
    char b[2000] = ""; int i;
    for (i = 1; i <= 3; i++) {
      long long seg = dia + i;
      sprintf(b + strlen(b), "tt500000%d -1 %d %lld %d %d 0 %d %d %lld\n", i, (int)(seg & 0x3fffffff) + 1,
              seg * 1000, i == 2, i == 2 ? 2 : 0, i == 2, i != 2, h);
    }
    disco = strdup(b);
    trakt_definir("token", "client");
    n = trakt_continuar(v, 40);
    printf("disco: %d pedidos\n", pedidos);
    assert(n == 40 && pedidos == 164);   // 2 e 3 do disco; 1 pergunta (episodio saiu hoje)
    puts("trakt_cw_memoria disco: PASS");
    return 0;
  }
  trakt_definir("token", "client");
  n = trakt_continuar(v, 40);
  printf("1a: %d item(ns), %d pedidos\n", n, pedidos);
  assert(n == 40 && pedidos == 166 && !trakt_continuar_parcial() && disco);
  pedidos = 0; nMarcados = 0;
  n = trakt_continuar(v, 40);
  printf("2a: %d item(ns), %d pedidos\n", n, pedidos);
  assert(n == 40 && pedidos == 0 && !trakt_continuar_parcial());
  assert(apSerie && apFilme);
  assert(marca("tt5000004") == 1);   // da memoria, com proximo anunciado: continua visto
  assert(marca("tt5000003") == 1 && marca("tt5000002") == 0);   // o selo de vista continua saindo
  trakt_definir("token novo", "client");                        // token renovado: nada se perde
  n = trakt_continuar(v, 40);
  assert(n == 40 && pedidos == 0);
  semRede = 1;
  n = trakt_continuar(v, 40);
  assert(n == 0 && trakt_continuar_parcial() && !trakt_continuar_falhou());
  puts("trakt_cw_memoria: PASS");
  return 0;
}
