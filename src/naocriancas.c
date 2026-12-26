// See naocriancas.h.
#include "naocriancas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int comparar(const void *a, const void *b) {
  long x = *(const long *)a, y = *(const long *)b;
  return x < y ? -1 : x > y;
}

long *naocriancas_ler(const char *json, int *n) {
  const char *p = json ? strstr(json, "\"ids\"") : NULL, *f;
  long *v = NULL;
  int k = 0, cap = 0;
  *n = -1;
  if (!p || !(p = strchr(p, '[')) || !(f = strchr(p, ']'))) return NULL;
  while ((p = strstr(p, "\"tt")) != NULL && p < f) {
    char *fim;
    long id = strtol(p + 3, &fim, 10);
    if (fim > p + 3 && *fim == '"') {
      if (k == cap) {
        long *m = realloc(v, sizeof *v * (size_t)(cap = cap ? cap * 2 : 128));
        if (!m) { free(v); return NULL; }
        v = m;
      }
      v[k++] = id;
    }
    p = fim;
  }
  if (k) qsort(v, (size_t)k, sizeof *v, comparar);
  *n = k;
  return v;
}

int naocriancas_tem(const long *ids, int n, const char *imdb) {
  char *fim;
  long id;
  if (n <= 0 || !imdb || strncmp(imdb, "tt", 2)) return 0;
  id = strtol(imdb + 2, &fim, 10);
  if (fim == imdb + 2 || (*fim && *fim != ':')) return 0;
  return bsearch(&id, ids, (size_t)n, sizeof *ids, comparar) != NULL;
}

#ifndef NV_NAOCRIANCAS_PURO
#include "cleanstream.h"
#include "dados.h"
#include "descoberta.h"
#include "perfilinfantil.h"
#include "rede.h"
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>

#define ARQ "nao-infantil.json"
#define DE_NOVO_S (6 * 3600)   // a fresh list
#define FALHOU_S 120
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static long *lista;
static int nLista = -1, lido;
static atomic_int pedindo;
static time_t proxima;

// With the lock.
static void lerDisco(void) {
  char *b;
  if (lido) return;
  lido = 1;
  b = dados_ler(ARQ);
  if (b) { lista = naocriancas_ler(b, &nLista); free(b); }
}

static void *fio(void *u) {
  const char *b = cleanstream_base();
  char url[1200], *r = NULL;
  int st = 0, n = -1, mudou = 0;
  size_t lb = b ? strlen(b) : 0;
  (void)u;
  while (lb && b[lb - 1] == '/') lb--;
  if (lb && snprintf(url, sizeof url, "%.*s/api/not-for-children", (int)lb, b) < (int)sizeof url) {
    const char *cab[] = { "Accept: application/json", NULL };
    r = rede_baixar_st(url, 20, cab, &st);
  }
  if (r && st >= 200 && st < 300) {
    long *v = naocriancas_ler(r, &n);
    if (n >= 0) {
      pthread_mutex_lock(&trava);
      lerDisco();
      mudou = n != nLista || (n > 0 && memcmp(v, lista, sizeof *v * (size_t)n));
      if (mudou) { free(lista); lista = v; nLista = n; } else free(v);
      pthread_mutex_unlock(&trava);
      if (mudou) dados_gravar(ARQ, r);
    }
  }
  free(r);
  printf("[clean] not for children: %d title(s)%s, HTTP %d\n", n, mudou ? ", new list" : "", st); fflush(stdout);
  proxima = time(NULL) + (n >= 0 ? DE_NOVO_S : FALHOU_S);
  if (mudou && perfil_infantil_ativo()) desc_repetir();
  atomic_store(&pedindo, 0);
  return NULL;
}

void naocriancas_passo(void) {
  pthread_t t;
  if (!perfil_infantil_ativo() || atomic_load(&pedindo) || time(NULL) < proxima) return;
  if (!cleanstream_base() || !cleanstream_base()[0]) return;
  atomic_store(&pedindo, 1);
  if (pthread_create(&t, NULL, fio, NULL) == 0) pthread_detach(t);
  else { proxima = time(NULL) + FALHOU_S; atomic_store(&pedindo, 0); }
}

int naocriancas_oculta(const char *imdb) {
  int r;
  if (!perfil_infantil_ativo()) return 0;
  pthread_mutex_lock(&trava);
  lerDisco();
  r = naocriancas_tem(lista, nLista, imdb);
  pthread_mutex_unlock(&trava);
  return r;
}
#endif
