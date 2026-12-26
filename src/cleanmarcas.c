// See cleanmarcas.h. One file per mark: "<tries> <path>\n<body>".
#include "cleanmarcas.h"
#include "dados.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static int quantas = -1;   // -1 = not looked yet

static void nomeDe(char *d, size_t n, int i) { snprintf(d, n, "clean-marca-espera-%d.txt", i); }

static int gravarEm(int i, int tentativas, const char *caminho, const char *corpo) {
  char nome[48];
  size_t n = strlen(caminho) + strlen(corpo) + 32;
  char *b = malloc(n);
  int ok;
  if (!b) return 0;
  snprintf(b, n, "%d %s\n%s", tentativas, caminho, corpo);
  nomeDe(nome, sizeof nome, i);
  ok = dados_gravar(nome, b);
  free(b);
  return ok;
}
static char *lerDe(int i) { char nome[48]; nomeDe(nome, sizeof nome, i); return dados_ler(nome); }
static void apagarDe(int i) { char nome[48]; nomeDe(nome, sizeof nome, i); dados_apagar(nome); }

// With the lock. The files are 0..quantas-1, oldest first.
static void contar(void) {
  if (quantas >= 0) return;
  for (quantas = 0; quantas < CLEANMARCAS_MAX; quantas++) {
    char *b = lerDe(quantas);
    if (!b) break;
    free(b);
  }
}
static void tirarPrimeira(void) {
  int i;
  for (i = 1; i < quantas; i++) {
    char *b = lerDe(i), nome[48];
    nomeDe(nome, sizeof nome, i - 1);
    if (b) dados_gravar(nome, b);
    free(b);
  }
  apagarDe(--quantas);
}

int cleanmarcas_guardar(const char *caminho, const char *corpo) {
  int ok = 0;
  if (!caminho || caminho[0] != '/' || strchr(caminho, '\n') || !corpo || !corpo[0]) return 0;
  pthread_mutex_lock(&trava);
  contar();
  if (quantas < CLEANMARCAS_MAX && gravarEm(quantas, 0, caminho, corpo)) { quantas++; ok = 1; }
  pthread_mutex_unlock(&trava);
  return ok;
}

int cleanmarcas_n(void) {
  int n;
  pthread_mutex_lock(&trava); contar(); n = quantas; pthread_mutex_unlock(&trava);
  return n;
}

int cleanmarcas_enviar(const char *base, int (*enviar)(const char *, const char *, char **)) {
  int sairam = 0;
  size_t lb = base ? strlen(base) : 0;
  while (lb && base[lb - 1] == '/') lb--;
  if (!lb || !enviar) return 0;
  for (;;) {
    char *b, *corpo, *caminho, url[1200];
    int st, tentativas;
    pthread_mutex_lock(&trava); contar(); b = quantas > 0 ? lerDe(0) : NULL;
    if (quantas > 0 && !b) quantas = 0;
    pthread_mutex_unlock(&trava);
    if (!b) return sairam;
    tentativas = atoi(b);
    corpo = strchr(b, '\n'); caminho = strchr(b, ' ');
    if (!corpo || !caminho || caminho > corpo) st = 400;   // a damaged file: out
    else {
      *corpo++ = 0; caminho++;
      st = snprintf(url, sizeof url, "%.*s%s", (int)lb, base, caminho) < (int)sizeof url ? enviar(url, corpo, NULL) : 400;
    }
    // 429 = too many in an hour, 401/403/408: not the mark's fault
    { int fica = st < 200 || st >= 500 || st == 429 || st == 408 || st == 401;
      printf("[nuvioclean] waiting mark: HTTP %d (%s)\n", st, st >= 200 && st < 300 ? "sent" : fica ? "waits" : "refused, dropped"); fflush(stdout);
      pthread_mutex_lock(&trava);
      if (!fica || tentativas + 1 >= CLEANMARCAS_TENTATIVAS) { tirarPrimeira(); sairam++; }
      else gravarEm(0, tentativas + 1, caminho, corpo);
      pthread_mutex_unlock(&trava);
      free(b);
      if (fica) return sairam; }
  }
}

#ifndef NV_CLEANMARCAS_PURO
#include "cleanstream.h"
#include <SDL2/SDL.h>
#include <stdatomic.h>
static atomic_int enviando;
static void *fio(void *u) {
  (void)u;
  cleanmarcas_enviar(cleanstream_base(), cleanstream_enviar);
  atomic_store(&enviando, 0);
  return NULL;
}
void cleanmarcas_passo(void) {
  static Uint32 proxima;
  Uint32 agora = SDL_GetTicks();
  pthread_t t;
  if (!proxima) proxima = agora + 60000u;   // the start of the app has enough to do
  if ((Sint32)(agora - proxima) < 0) return;
  proxima = agora + 300000u;
  if (atomic_load(&enviando) || !cleanmarcas_n() || !cleanstream_base() || !cleanstream_base()[0]) return;
  atomic_store(&enviando, 1);
  if (pthread_create(&t, NULL, fio, NULL) == 0) pthread_detach(t); else atomic_store(&enviando, 0);
}
#endif
