// Nuvio Clean Legacy: award bands on the Home's Library row (the owner, 21/12/2026: "the library row
// should get all the information: awards, cinema and digital dates..."). See premioslib.h.
#include "premioslib.h"
#include "premios.h"
#include "cleanstream.h"
#include "idbase.h"
#include "rede.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PL_IDS 600      // titles remembered (asked or answered)
#define PL_PREMIOS 3000 // award rows kept
#define PL_LOTE 40      // ids in one request (the server's limit)

typedef struct { char id[16]; int estado; time_t quando; } PlId;   // estado: 0 waiting, 1 asked, 2 answered
static PlId ids[PL_IDS];
static int nIds;
static Premio *premios;
static int nPremios;
static int vivo;
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;

static PlId *achar(const char *id) {
  for (int i = 0; i < nIds; i++) if (!strcmp(ids[i].id, id)) return &ids[i];
  return NULL;
}

// Background job: while ids are waiting, ask the skip server for up to 40 of them at a time.
static void *buscar(void *arg) {
  (void)arg;
  for (;;) {
    char lista[PL_LOTE * 17 + 1] = "";
    size_t k = 0;
    int n = 0;
    pthread_mutex_lock(&trava);
    for (int i = 0; i < nIds && n < PL_LOTE; i++)
      if (ids[i].estado == 0) {
        k += (size_t)snprintf(lista + k, sizeof lista - k, "%s%s", n ? "," : "", ids[i].id);
        ids[i].estado = 1;
        n++;
      }
    if (!n) { vivo = 0; pthread_mutex_unlock(&trava); return NULL; }
    pthread_mutex_unlock(&trava);

    const char *b = cleanstream_base();
    char *corpo = NULL;
    int st = 0;
    if (b && b[0]) {
      size_t lb = strlen(b);
      while (lb && b[lb - 1] == '/') lb--;
      char url[1200];
      snprintf(url, sizeof url, "%.*s/api/awards/works?movie=&tv=&imdb=%s", (int)lb, b, lista);
      const char *cab[] = { "Accept: application/json", NULL };
      corpo = rede_baixar_st(url, 60, cab, &st);
      if (corpo && (st < 200 || st > 299)) { free(corpo); corpo = NULL; }
    }
    Premio *v = corpo ? calloc(PL_PREMIOS, sizeof *v) : NULL;
    int lidos = v ? premios_ler(corpo, v, PL_PREMIOS) : -1;
    free(corpo);
    pthread_mutex_lock(&trava);
    time_t agora = time(NULL);
    for (int i = 0; i < nIds; i++)
      if (ids[i].estado == 1) { ids[i].estado = lidos >= 0 ? 2 : 3; ids[i].quando = agora; }
    if (lidos > 0 && premios) {
      // Newest rows win when full: the oldest ones are dropped from the front
      if (nPremios + lidos > PL_PREMIOS) {
        int sai = nPremios + lidos - PL_PREMIOS;
        if (sai > nPremios) sai = nPremios;
        memmove(premios, premios + sai, sizeof *premios * (size_t)(nPremios - sai));
        nPremios -= sai;
      }
      int cabe = lidos < PL_PREMIOS - nPremios ? lidos : PL_PREMIOS - nPremios;
      memcpy(premios + nPremios, v, sizeof *v * (size_t)cabe);
      nPremios += cabe;
    }
    pthread_mutex_unlock(&trava);
    free(v);
    printf("[biblioteca] premios da fileira: %d titulo(s), %s\n", n, lidos >= 0 ? "ok" : "sem resposta");
    fflush(stdout);
  }
}

int premioslib_selo(const char *imdb, const char *tipo, char *dst, size_t tam, int *venceu, int *outros) {
  if (dst && tam) dst[0] = 0;
  if (!imdb || !idbase_e_imdb(imdb) || strlen(imdb) >= 16) return 0;
  int r = 0, iniciar = 0;
  pthread_mutex_lock(&trava);
  if (!premios) premios = calloc(PL_PREMIOS, sizeof *premios);
  PlId *p = achar(imdb);
  if (!p) {
    if (nIds >= PL_IDS) {   // full: forget the oldest answered one
      int velho = -1;
      for (int i = 0; i < nIds; i++) if (ids[i].estado >= 2 && (velho < 0 || ids[i].quando < ids[velho].quando)) velho = i;
      if (velho >= 0) { ids[velho] = ids[--nIds]; }
    }
    if (nIds < PL_IDS) { p = &ids[nIds++]; memset(p, 0, sizeof *p); snprintf(p->id, sizeof p->id, "%s", imdb); }
  } else if (p->estado == 3 && time(NULL) - p->quando >= 60) p->estado = 0;   // failed: again after a minute
  if (p && p->estado == 0 && !vivo) { vivo = 1; iniciar = 1; }
  if (premios && nPremios > 0)
    r = premios_selo(premios, nPremios, 0, tipo && !strcmp(tipo, "series") ? "tv" : "movie", imdb,
                     dst, tam, venceu, outros);
  pthread_mutex_unlock(&trava);
  if (iniciar) {
    pthread_t t;
    if (pthread_create(&t, NULL, buscar, NULL) == 0) pthread_detach(t);
    else { pthread_mutex_lock(&trava); vivo = 0; pthread_mutex_unlock(&trava); }
  }
  return r;
}
