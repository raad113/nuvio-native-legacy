// Nuvio Clean Legacy: awards and watched marks for the details page's Recommendations (see premiosrel.h).
// The recommendations come from TMDB ("tmdb:<id>") or Trakt ("tt..."). Awards: the skip server by
// TMDB id or IMDb id. Watched marks need the IMDb id (the history is kept by IMDb), so a "tmdb:"
// recommendation gets its IMDb id from TMDB's external_ids, one at a time, like the filmography.
#include "premiosrel.h"
#include "catalogo.h"
#include "premios.h"
#include "cleanstream.h"
#include "descoberta.h"
#include "idbase.h"
#include "rede.h"
#include "js.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TMDB "https://api.themoviedb.org/3"
#define PR_MAX 400
#define PR_IDS 40

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static Premio lista[PR_MAX];
static int nLista, vivo;
static char pedida[1400], feita[1400];   // the ids asked (comma list, with "s"/"m" for series/film) and answered
static time_t falhouEm;
static struct { long tmdb; char imdb[16]; } mapa[PR_IDS];   // tmdb -> imdb for the watched marks
static int nMapa;

static void *buscar(void *arg) {
  (void)arg;
  for (;;) {
    char ids[1400];
    pthread_mutex_lock(&trava);
    snprintf(ids, sizeof ids, "%s", pedida);
    pthread_mutex_unlock(&trava);
    // ids: "<s|m>,id,id,..." where each id is tt... or tmdb:N
    int serie = ids[0] == 's';
    char filmes[700] = "", imdbs[700] = ""; size_t kf = 0, ki = 0;
    long tmdbs[PR_IDS]; int nt = 0;
    for (char *p = ids + 2; *p; ) {
      char *f = strchr(p, ','); size_t l = f ? (size_t)(f - p) : strlen(p);
      char um[24]; snprintf(um, sizeof um, "%.*s", (int)(l < 23 ? l : 23), p);
      if (!strncmp(um, "tmdb:", 5)) {
        long t = atol(um + 5);
        if (t > 0 && kf + 14 < sizeof filmes) { kf += (size_t)snprintf(filmes + kf, sizeof filmes - kf, "%s%ld", kf ? "," : "", t); if (nt < PR_IDS) tmdbs[nt++] = t; }
      } else if (idbase_e_imdb(um) && ki + 14 < sizeof imdbs) ki += (size_t)snprintf(imdbs + ki, sizeof imdbs - ki, "%s%s", ki ? "," : "", um);
      if (!f) break;
      p = f + 1;
    }
    // 1) awards from the skip server
    const char *b = cleanstream_base();
    int st = 0; char *corpo = NULL;
    if (b && b[0]) {
      size_t lb = strlen(b);
      while (lb && b[lb - 1] == '/') lb--;
      char url[1800];
      snprintf(url, sizeof url, "%.*s/api/awards/works?%s=%s&imdb=%s", (int)lb, b, serie ? "tv" : "movie", filmes, imdbs);
      const char *cab[] = { "Accept: application/json", NULL };
      corpo = rede_baixar_st(url, 60, cab, &st);
      if (corpo && (st < 200 || st > 299)) { free(corpo); corpo = NULL; }
    }
    Premio *v = corpo ? calloc(PR_MAX, sizeof *v) : NULL;
    int n = v ? premios_ler(corpo, v, PR_MAX) : -1;
    free(corpo);
    pthread_mutex_lock(&trava);
    if (n >= 0) { nLista = n; if (n) memcpy(lista, v, sizeof *v * (size_t)n); snprintf(feita, sizeof feita, "%s", ids); falhouEm = 0; }
    else falhouEm = time(NULL);
    pthread_mutex_unlock(&trava);
    free(v);
    printf("[pessoa] recommendation awards from the server: %s\n", n >= 0 ? "ok" : "no answer"); fflush(stdout);
    // 2) IMDb ids of the "tmdb:" recommendations, for the watched marks
    const char *chave = desc_chave_tmdb()[0] ? desc_chave_tmdb() : desc_chave_tmdb_reserva();
    int achados = 0;
    for (int i = 0; chave && chave[0] && i < nt; i++) {
      int ja = 0;
      pthread_mutex_lock(&trava);
      for (int k = 0; k < nMapa && !ja; k++) ja = mapa[k].tmdb == tmdbs[i];
      int mudou = strcmp(ids, pedida) != 0;
      pthread_mutex_unlock(&trava);
      if (mudou) break;
      if (ja) continue;
      char url[220], im[16] = "";
      snprintf(url, sizeof url, "%s/%s/%ld/external_ids?api_key=%s", TMDB, serie ? "tv" : "movie", tmdbs[i], chave);
      char *c = rede_baixar(url, 15);
      if (c) { js_texto(c, NULL, "imdb_id", im, sizeof im); free(c); }
      pthread_mutex_lock(&trava);
      int k = nMapa < PR_IDS ? nMapa++ : (int)(tmdbs[i] % PR_IDS);
      mapa[k].tmdb = tmdbs[i];
      snprintf(mapa[k].imdb, sizeof mapa[k].imdb, "%s", idbase_e_imdb(im) ? im : "");
      pthread_mutex_unlock(&trava);
      if (idbase_e_imdb(im)) { achados++; cat_historico_apelido(tmdbs[i], serie ? "series" : "movie", im); }
    }
    if (nt) { printf("[pessoa] recommendation imdb ids found: %d of %d (watched marks)\n", achados, nt); fflush(stdout); }
    pthread_mutex_lock(&trava);
    int outra = strcmp(ids, pedida) != 0;
    if (!outra) vivo = 0;
    pthread_mutex_unlock(&trava);
    if (!outra) return NULL;
  }
}

void premiosrel_pedir(const char *const *ids, int n, int serie) {
  char lst[1400]; size_t k = (size_t)snprintf(lst, sizeof lst, "%c", serie ? 's' : 'm');
  int algum = 0;
  for (int i = 0; i < n && k + 24 < sizeof lst; i++) {
    const char *id = ids[i];
    if (!id || strlen(id) > 20) continue;
    if (strncmp(id, "tt", 2) && strncmp(id, "tmdb:", 5)) continue;
    k += (size_t)snprintf(lst + k, sizeof lst - k, ",%s", id);
    algum = 1;
  }
  if (!algum) return;
  pthread_mutex_lock(&trava);
  int nova = strcmp(lst, pedida) != 0;
  int deNovo = !nova && strcmp(lst, feita) && falhouEm && time(NULL) - falhouEm >= 60;
  if (nova || deNovo) {
    snprintf(pedida, sizeof pedida, "%s", lst);
    if (!vivo) {
      pthread_t t;
      vivo = 1;
      if (pthread_create(&t, NULL, buscar, NULL) == 0) pthread_detach(t); else vivo = 0;
    }
  }
  pthread_mutex_unlock(&trava);
}

int premiosrel_selo(const char *id, int serie, char *dst, size_t tam, int *venceu, int *outros) {
  if (dst && tam) dst[0] = 0;
  if (!id) return 0;
  long tmdb = !strncmp(id, "tmdb:", 5) ? atol(id + 5) : 0;
  const char *imdb = tmdb ? "" : id;
  if (!tmdb && strncmp(id, "tt", 2)) return 0;
  pthread_mutex_lock(&trava);
  int r = nLista > 0 && premios_selo(lista, nLista, tmdb, serie ? "tv" : "movie", imdb, dst, tam, venceu, outros);
  pthread_mutex_unlock(&trava);
  return r;
}

int premiosrel_imdb(const char *id, char *dst, size_t tam) {
  if (!dst || !tam) return 0;
  dst[0] = 0;
  if (!id) return 0;
  if (!strncmp(id, "tt", 2)) { snprintf(dst, tam, "%s", id); return 1; }
  long tmdb = !strncmp(id, "tmdb:", 5) ? atol(id + 5) : 0;
  if (tmdb <= 0) return 0;
  pthread_mutex_lock(&trava);
  for (int k = 0; k < nMapa; k++) if (mapa[k].tmdb == tmdb && mapa[k].imdb[0]) { snprintf(dst, tam, "%s", mapa[k].imdb); break; }
  pthread_mutex_unlock(&trava);
  return dst[0] != 0;
}
