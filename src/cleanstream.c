// Nuvio Clean Legacy: a lista de pulos do servidor. Ver cleanstream.h.
#include "cleanstream.h"
#include "dados.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifndef NV_CLEANSTREAM_TESTE
#include "rede.h"
#endif

#ifndef NV_CLEANSTREAM_URL
#define NV_CLEANSTREAM_URL ""
#endif

// Os niveis do Nuvio Clean por padrao (o stage 3 os torna escolha de cada perfil)
#define CLEAN_NIVEIS "{\"nudity\":\"high\",\"sex\":\"high\",\"violence\":\"medium\",\"language\":\"high\",\"drugs\":\"off\",\"fear\":\"off\"}"
#define CLEAN_MAX 400
#define CLEAN_SALVOS_MAX 300
#define CLEAN_INDICE "cleanstream-salvos.txt"
#define CLEAN_LIGADO "cleanstream-ligado.txt"
#define CLEAN_TENTATIVAS 9

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static unsigned geracao;
static CleanItem itens[CLEAN_MAX];
static int nItens, estado = CLEAN_NADA;
static char base[512] = NV_CLEANSTREAM_URL;
static unsigned intervaloMs = 60000;
#ifdef NV_CLEANSTREAM_TESTE
static int ligadoCache = -1;
#endif

#ifndef NV_CLEANSTREAM_TESTE
static int buscarPadrao(const char *url, char **corpo, int *status) {
  RedePedido q; RedeResposta r; int ok;
  memset(&q, 0, sizeof q); memset(&r, 0, sizeof r);
  q.url = url; q.seguir = 1; q.prazo_ms = 12000;
  ok = rede_pedir(&q, &r);
  *status = ok ? r.status : 0; *corpo = NULL;
  if (ok && r.status >= 200 && r.status <= 299 && r.corpo) { *corpo = r.corpo; r.corpo = NULL; }
  rede_resposta_limpar(&r);
  return *status;
}
static int (*buscar)(const char *, char **, int *) = buscarPadrao;
#else
static int (*buscar)(const char *, char **, int *) = NULL;
#endif

void cleanstream_definir_buscador(int (*f)(const char *, char **, int *)) { if (f) buscar = f; }
void cleanstream_definir_base(const char *b) { pthread_mutex_lock(&trava); snprintf(base, sizeof base, "%s", b ? b : ""); pthread_mutex_unlock(&trava); }
void cleanstream_definir_intervalo_ms(unsigned ms) { intervaloMs = ms; }
int  cleanstream_tem_servidor(void) { return base[0] != 0; }

static void codificar(char *dst, size_t n, const char *s) {
  static const char HEX[] = "0123456789ABCDEF";
  size_t k = 0;
  for (; *s && k + 4 < n; s++) {
    unsigned char c = (unsigned char)*s;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
      dst[k++] = (char)c;
    else { dst[k++] = '%'; dst[k++] = HEX[c >> 4]; dst[k++] = HEX[c & 15]; }
  }
  dst[k] = 0;
}

static int idValido(const char *imdb) {
  if (!imdb || imdb[0] != 't' || imdb[1] != 't' || !imdb[2]) return 0;
  for (const char *p = imdb + 2; *p; p++) if (*p < '0' || *p > '9') return 0;
  return 1;
}

int cleanstream_montar_url(char *url, size_t n, const char *b, const char *imdb, int t, int e) {
  if (!b || !b[0] || !idValido(imdb)) return 0;
  char id[64], idc[128], cfg[256];
  if (t > 0 && e > 0) snprintf(id, sizeof id, "%s:%d:%d", imdb, t, e); else snprintf(id, sizeof id, "%s", imdb);
  codificar(idc, sizeof idc, id);
  codificar(cfg, sizeof cfg, CLEAN_NIVEIS);
  size_t lb = strlen(b);
  int barra = lb > 0 && b[lb - 1] == '/';
  int k = snprintf(url, n, "%.*s/api/skips/%s?pending=1&config=%s", (int)(barra ? lb - 1 : lb), b, idc, cfg);
  return k > 0 && (size_t)k < n;
}

// Nome do arquivo guardado: hash do id e dos niveis
static void nomeSalvo(char *dst, size_t n, const char *id) {
  unsigned long h = 1469598103934665603UL;
  for (const char *p = id; *p; p++) { h ^= (unsigned char)*p; h *= 1099511628211UL; }
  for (const char *p = CLEAN_NIVEIS; *p; p++) { h ^= (unsigned char)*p; h *= 1099511628211UL; }
  snprintf(dst, n, "cleanstream-%016lx.json", h);
}

// Guarda a resposta e poe o nome no topo do indice; acima de 300, apaga os mais velhos
// Dois pedidos podem salvar ao mesmo tempo (um titulo novo antes do anterior terminar):
// uma trava so para o indice, e strtok_r em vez de strtok (que guarda estado global).
static pthread_mutex_t travaIndice = PTHREAD_MUTEX_INITIALIZER;
static void salvarLocked(const char *nome, const char *corpo);
static void salvar(const char *nome, const char *corpo) {
  pthread_mutex_lock(&travaIndice); salvarLocked(nome, corpo); pthread_mutex_unlock(&travaIndice);
}
static void salvarLocked(const char *nome, const char *corpo) {
  if (!dados_gravar(nome, corpo)) return;
  char *idx = dados_ler(CLEAN_INDICE);
  size_t cap = strlen(nome) + 2 + (idx ? strlen(idx) : 0) + 1;
  char *novo = malloc(cap);
  if (!novo) { free(idx); return; }
  int k = snprintf(novo, cap, "%s\n", nome), linhas = 1;
  char *resto = NULL;
  for (char *l = idx ? strtok_r(idx, "\n", &resto) : NULL; l; l = strtok_r(NULL, "\n", &resto)) {
    if (!*l || !strcmp(l, nome)) continue;
    if (linhas >= CLEAN_SALVOS_MAX) { dados_apagar(l); continue; }
    k += snprintf(novo + k, cap - (size_t)k, "%s\n", l); linhas++;
  }
  dados_gravar(CLEAN_INDICE, novo);
  free(novo); free(idx);
}

static void publicar(unsigned g, const CleanItem *v, int n, int e) {
  pthread_mutex_lock(&trava);
  if (g == geracao) {
    if (n > CLEAN_MAX) n = CLEAN_MAX;
    if (n > 0) memcpy(itens, v, sizeof *v * (size_t)n);
    nItens = n < 0 ? 0 : n; estado = e;
  }
  pthread_mutex_unlock(&trava);
}
static int vale(unsigned g) { int v; pthread_mutex_lock(&trava); v = (g == geracao); pthread_mutex_unlock(&trava); return v; }

typedef struct { char url[1024], nome[64]; unsigned g; } Pedido;

// Uma tentativa: 1 quando terminou (lista nova ou "sem cenas"), 0 quando falhou
static int tentar(Pedido *p, CleanItem *v) {
  char *corpo = NULL; int status = 0;
  if (buscar) buscar(p->url, &corpo, &status);
  if (status >= 200 && status <= 299 && corpo) {
    int n = clean_extrair(corpo, v, CLEAN_MAX);
    if (n >= 0) { salvar(p->nome, corpo); free(corpo); publicar(p->g, v, n, CLEAN_OK); return 1; }
  } else if (status == 404) { free(corpo); publicar(p->g, v, 0, CLEAN_OK); return 1; }
  free(corpo);
  return 0;
}

static void *trabalhar(void *arg) {
  Pedido *p = arg;
  CleanItem *v = malloc(sizeof *v * CLEAN_MAX);
  if (!v) { free(p); return NULL; }
  if (!tentar(p, v) && vale(p->g)) {
    char *salvo = dados_ler(p->nome);
    int n = salvo ? clean_extrair(salvo, v, CLEAN_MAX) : -1;
    free(salvo);
    if (n >= 0) publicar(p->g, v, n, CLEAN_SALVO);
    else {
      publicar(p->g, v, 0, CLEAN_FALHOU);
      for (int i = 0; i < CLEAN_TENTATIVAS && vale(p->g); i++) {
        usleep(intervaloMs * 1000u);
        if (!vale(p->g) || tentar(p, v)) break;
      }
    }
  }
  free(v); free(p);
  return NULL;
}

void cleanstream_pedir(const char *imdb, int t, int e) {
  Pedido *p = calloc(1, sizeof *p);
  if (!p) return;
  pthread_mutex_lock(&trava);
  p->g = ++geracao; nItens = 0;
  int ok = cleanstream_montar_url(p->url, sizeof p->url, base, imdb, t, e);
  estado = !base[0] ? CLEAN_SEM_SERVIDOR : ok ? CLEAN_CARREGANDO : CLEAN_NADA;
  pthread_mutex_unlock(&trava);
  if (!ok) { free(p); return; }
  char id[64];
  if (t > 0 && e > 0) snprintf(id, sizeof id, "%s:%d:%d", imdb, t, e); else snprintf(id, sizeof id, "%s", imdb);
  nomeSalvo(p->nome, sizeof p->nome, id);
  pthread_t fio;
  if (pthread_create(&fio, NULL, trabalhar, p) == 0) pthread_detach(fio); else free(p);
}

void cleanstream_desligar(void) {
  pthread_mutex_lock(&trava);
  ++geracao; nItens = 0; estado = CLEAN_NADA;
  pthread_mutex_unlock(&trava);
}

int cleanstream_itens(CleanItem *out, int max, int *e) {
  pthread_mutex_lock(&trava);
  int n = nItens < max ? nItens : max;
  if (n > 0 && out) memcpy(out, itens, sizeof *out * (size_t)n);
  if (e) *e = estado;
  pthread_mutex_unlock(&trava);
  return n;
}

#ifndef NV_CLEANSTREAM_TESTE
#include "ajustes.h"
// No app o ajuste e o "Nuvio Clean" da tela de Ajustes (AJ_NUVIO_CLEAN, ajustes.c)
int cleanstream_ligado(void) { return ajustes_nuvio_clean(); }
void cleanstream_definir_ligado(int l) { (void)l; }
#else
int cleanstream_ligado(void) {
  if (ligadoCache < 0) {
    char *s = dados_ler(CLEAN_LIGADO);
    ligadoCache = !(s && s[0] == '0');
    free(s);
  }
  return ligadoCache;
}
void cleanstream_definir_ligado(int l) {
  ligadoCache = l ? 1 : 0;
  dados_gravar(CLEAN_LIGADO, l ? "1" : "0");
}
#endif
