// See iaaula.h.
#include "iaaula.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *iaaula_rotulo(const char *cat, const char *sev) {
  if (!strcmp(cat, "nudity")) return "nudity";
  if (!strcmp(cat, "sex")) return !strcmp(sev, "low") ? "kissing" : "sex";
  return NULL;
}
void iaaula_sabidas(const CleanItem *v, int n, int colocadas, char *d, size_t tam) {
  size_t k = 0;
  if (!tam) return;
  d[0] = 0;
  for (int i = 0; i < n; i++) {
    const CleanItem *x = &v[i];
    if (x->audio) continue;
    const char *r = x->confirmada && !x->disputada && !x->ia && colocadas ? iaaula_rotulo(x->categoria, x->severidade) : NULL;
    char um[64];
    int w = snprintf(um, sizeof um, "%s,%ld,%ld;", r ? r : "-", x->ini_ms, x->fim_ms);
    if (w <= 0 || (size_t)w >= sizeof um || k + (size_t)w >= tam) break;
    memcpy(d + k, um, (size_t)w + 1); k += (size_t)w;
  }
}
char *iaaula_corpo(const char *aulas, const char *arq) {
  if (!aulas || aulas[0] != '{' || !aulas[1]) return NULL;
  size_t n = strlen(aulas) + (arq ? strlen(arq) : 0) * 6 + 64, k;
  char *b = malloc(n);
  if (!b) return NULL;
  k = (size_t)snprintf(b, n, "{\"copy\":{\"name\":\"");
  for (const char *s = arq ? arq : ""; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { b[k++] = '\\'; b[k++] = (char)c; }
    else if (c < 0x20) k += (size_t)snprintf(b + k, n - k, "\\u%04x", c);
    else b[k++] = (char)c;
  }
  snprintf(b + k, n - k, "\",\"size\":0},%s", aulas + 1);
  return b;
}
int iaaula_url(char *d, size_t tam, const char *base, const char *imdb, int t, int e) {
  size_t lb = base ? strlen(base) : 0;
  int w;
  while (lb && base[lb - 1] == '/') lb--;
  if (!lb || !imdb || strncmp(imdb, "tt", 2) || !imdb[2] || strspn(imdb + 2, "0123456789") != strlen(imdb + 2)) return 0;
  if (t > 0 && e > 0) w = snprintf(d, tam, "%.*s/api/teach/%s%%3A%d%%3A%d", (int)lb, base, imdb, t, e);
  else w = snprintf(d, tam, "%.*s/api/teach/%s", (int)lb, base, imdb);
  return w > 0 && (size_t)w < tam;
}

#ifndef NV_IAAULA_PURO
#include "cleanstream.h"
#include "dados.h"
#include "rede.h"
#include <SDL2/SDL.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <unistd.h>
#define CABECA_EM "clean-ia-cabeca.txt"
#define CABECA_CADA_S (6 * 3600)

// Main thread only
static char filmeImdb[32], filmeArq[300]; static int filmeT, filmeE;
static Uint32 passoEm;
static atomic_int trabalhando;

typedef struct { char *aulas; char *sabidas; char url[700], arq[300]; } Envio;
static void soltar(Envio *p) { free(p->aulas); free(p->sabidas); free(p); }
static void *fioEnvio(void *u) {
  Envio *p = u;
  int doFim = p->aulas != NULL;
  if (!doFim) p->aulas = iatv_aulas(1, p->sabidas, 0);
  char *corpo = p->aulas && p->aulas[0] ? iaaula_corpo(p->aulas, p->arq) : NULL;
  if (corpo) {
    int n = 0, st;
    for (const char *s = corpo; (s = strstr(s, "\"label\":")); s++) n++;
    st = cleanstream_enviar(p->url, corpo, NULL);
    if (st <= 0 || st >= 500) { sleep(5); st = cleanstream_enviar(p->url, corpo, NULL); }
    printf("[ia] teaching: %d example(s), %zu KB: HTTP %d%s\n", n, strlen(corpo) / 1024, st,
           st == 403 ? " (the editor key was not accepted)" : ""); fflush(stdout);
    free(corpo);
  }
  soltar(p);
  if (!doFim) atomic_store(&trabalhando, 0);
  return NULL;
}
static Envio *montar(const CleanItem *v, int n, int colocadas) {
  Envio *p = calloc(1, sizeof *p);
  size_t t = (size_t)(n > 0 ? n : 0) * 48 + 16;
  if (!p) return NULL;
  p->sabidas = malloc(t);
  if (!p->sabidas || !iaaula_url(p->url, sizeof p->url, cleanstream_base(), filmeImdb, filmeT, filmeE)) { soltar(p); return NULL; }
  iaaula_sabidas(v, n, colocadas, p->sabidas, t);
  snprintf(p->arq, sizeof p->arq, "%s", filmeArq);
  return p;
}
void iaaula_filme(const char *imdb, int t, int e, const char *arq) {
  snprintf(filmeImdb, sizeof filmeImdb, "%s", imdb ? imdb : ""); filmeT = t; filmeE = e;
  snprintf(filmeArq, sizeof filmeArq, "%s", arq ? arq : "");
  passoEm = 0;
}
void iaaula_ensinar(const char *r, const char *fonte, long ini, long fim) {
  if (r && cleanstream_editor()) iatv_ensinar(r, fonte, ini, fim);
}
void iaaula_passo(const CleanItem *v, int n, int colocadas) {
  static int era;
  Uint32 agora = SDL_GetTicks();
  int ed = cleanstream_editor();
  pthread_t t;
  if (!ed) { if (era) free(iatv_aulas(0, "", 0)); era = 0; return; }
  if (passoEm && agora - passoEm < 10000u) return;
  if (atomic_load(&trabalhando)) return;
  Envio *p = montar(v, n, colocadas);
  if (!p) return;
  era = 1; passoEm = agora ? agora : 1;
  atomic_store(&trabalhando, 1);
  if (pthread_create(&t, NULL, fioEnvio, p) == 0) pthread_detach(t); else { soltar(p); atomic_store(&trabalhando, 0); }
}
void iaaula_fim(const CleanItem *v, int n, int colocadas) {
  pthread_t t;
  if (!cleanstream_editor()) return;
  Envio *p = montar(v, n, colocadas);
  if (!p) return;
  p->aulas = iatv_aulas(1, p->sabidas, 1);   // here, before the AI forgets this film
  if (!p->aulas || !p->aulas[0] || pthread_create(&t, NULL, fioEnvio, p) != 0) { soltar(p); return; }
  pthread_detach(t);
}

static atomic_int vendoCabeca;
static void *fioCabeca(void *u) {
  char url[700], c1[300], c2[700], c3[160]; const char *cab[4] = { NULL }; int nc = 0, tem = iatv_cabeca_versao();
  const char *b = cleanstream_base(); size_t lb = strlen(b);
  (void)u;
  while (lb && b[lb - 1] == '/') lb--;
  snprintf(url, sizeof url, "%.*s/api/scene-head?have=%d", (int)lb, b, tem);
  if (cleanstream_cabecalhos(url, c1, sizeof c1, c2, sizeof c2) > 0) { if (c1[0]) cab[nc++] = c1; if (c2[0]) cab[nc++] = c2; }
  if (cleanstream_cabecalho_editor(url, c3, sizeof c3)) cab[nc++] = c3;
  RedePedido q; RedeResposta r; memset(&q, 0, sizeof q); memset(&r, 0, sizeof r);
  q.metodo = "GET"; q.url = url; q.cabecalhos = cab; q.prazo_ms = 30000; q.seguir = 1;
  int ok = rede_pedir(&q, &r);
  if (ok && r.status == 200 && r.corpo) {
    int v = iatv_cabeca_guardar(r.corpo, r.n_corpo);
    if (v != tem) printf("[ia] head from the server: version %d (had %d)\n", v, tem);
    if (v >= 0) { char s[32]; snprintf(s, sizeof s, "%ld", (long)time(NULL)); dados_gravar(CABECA_EM, s); }
  } else printf("[ia] head check: HTTP %d\n", ok ? r.status : 0);
  fflush(stdout);
  rede_resposta_limpar(&r);
  atomic_store(&vendoCabeca, 0);
  return NULL;
}
void iaaula_cabeca(void) {
  static Uint32 tentouEm;
  Uint32 ag = SDL_GetTicks();
  pthread_t t;
  if (!cleanstream_base()[0] || atomic_load(&vendoCabeca) || (tentouEm && ag - tentouEm < 600000u)) return;
  tentouEm = ag ? ag : 1;
  char *s = dados_ler(CABECA_EM);
  long em = s ? atol(s) : 0, agora = (long)time(NULL);
  free(s);
  if (em > 0 && agora >= em && agora - em < CABECA_CADA_S) return;
  atomic_store(&vendoCabeca, 1);
  if (pthread_create(&t, NULL, fioCabeca, NULL) == 0) pthread_detach(t); else atomic_store(&vendoCabeca, 0);
}

#ifndef NV_ANDROID
char *iatv_aulas(int editor, const char *sabidas, int fim) { (void)editor; (void)sabidas; (void)fim; return NULL; }
void  iatv_ensinar(const char *r, const char *f, long a, long b) { (void)r; (void)f; (void)a; (void)b; }
int   iatv_cabeca_versao(void) { return 0; }
int   iatv_cabeca_guardar(const char *r, size_t n) { (void)r; (void)n; return -1; }
#endif
#endif
