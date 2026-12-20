// Nuvio Clean Legacy: awards for the Recommendations row (see premiosrel.h).
#include "premiosrel.h"
#include "premios.h"
#include "cleanstream.h"
#include "rede.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PR_MAX 400
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static Premio lista[PR_MAX];
static int nLista, vivo;
static char pedida[1400], feita[1400];   // the ids asked (comma list) and the ones answered
static time_t falhouEm;

static void *buscar(void *arg) {
  (void)arg;
  for (;;) {
    char ids[1400];
    pthread_mutex_lock(&trava);
    snprintf(ids, sizeof ids, "%s", pedida);
    pthread_mutex_unlock(&trava);
    const char *b = cleanstream_base();
    char url[1800]; int st = 0; char *corpo = NULL;
    if (b && b[0]) {
      size_t lb = strlen(b);
      while (lb && b[lb - 1] == '/') lb--;
      snprintf(url, sizeof url, "%.*s/api/awards/works?imdb=%s", (int)lb, b, ids);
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
    int outra = strcmp(ids, pedida) != 0;
    if (!outra) vivo = 0;
    pthread_mutex_unlock(&trava);
    free(v);
    printf("[pessoa] recommendation awards from the server: %s\n", n >= 0 ? "ok" : "no answer"); fflush(stdout);
    if (!outra) return NULL;
  }
}

void premiosrel_pedir(const char *const *imdbs, int n) {
  char ids[1400]; size_t k = 0; ids[0] = 0;
  for (int i = 0; i < n && k + 16 < sizeof ids; i++)
    if (imdbs[i] && !strncmp(imdbs[i], "tt", 2) && strlen(imdbs[i]) < 13)
      k += (size_t)snprintf(ids + k, sizeof ids - k, "%s%s", k ? "," : "", imdbs[i]);
  if (!k) return;
  pthread_mutex_lock(&trava);
  int nova = strcmp(ids, pedida) != 0;
  int deNovo = !nova && strcmp(ids, feita) && falhouEm && time(NULL) - falhouEm >= 60;
  if ((nova || deNovo) && !(strcmp(ids, feita) == 0)) {
    snprintf(pedida, sizeof pedida, "%s", ids);
    if (!vivo) {
      pthread_t t;
      vivo = 1;
      if (pthread_create(&t, NULL, buscar, NULL) == 0) pthread_detach(t); else vivo = 0;
    }
  }
  pthread_mutex_unlock(&trava);
}

int premiosrel_selo(const char *imdb, int serie, char *dst, size_t tam, int *venceu, int *outros) {
  if (dst && tam) dst[0] = 0;
  if (!imdb || strncmp(imdb, "tt", 2)) return 0;
  pthread_mutex_lock(&trava);
  int r = nLista > 0 && premios_selo(lista, nLista, 0, serie ? "tv" : "movie", imdb, dst, tam, venceu, outros);
  pthread_mutex_unlock(&trava);
  return r;
}
