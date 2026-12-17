// Nuvio Clean Legacy: a lista de pulos do servidor. Ver cleanstream.h.
#include "cleanstream.h"
#include "dados.h"
#include "cleanalinhar.h"
#include <stdint.h>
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

#define CLEAN_COR_MAX 32
#define CLEAN_DESLOC "cleanstream-desloc.txt"
#define CLEAN_DESLOC_MAX 300

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static unsigned geracao;
static CleanItem itens[CLEAN_MAX];
static int nItens, estado = CLEAN_NADA;
// Stage 2a: a lista como veio (brutos) e o que ajuda a por cada item nesta copia. `itens`
// e o resultado publicado. Tudo da geracao atual (um titulo novo limpa).
static CleanItem brutos[CLEAN_MAX];
static int nBrutos, nCor;
static CleanCorrecao cors[CLEAN_COR_MAX];
static CleanFala *localFalas; static int nLocal; static char localFonte[16];
static long durLocal;
static char chaveCopia[64]; static int temAprendido; static long aprendido;
static int rodadas, movido;           // posicionamentos publicados nesta geracao; maior mudanca
static unsigned versaoBase;           // muda a cada lista nova ou copia nova: rodada velha nao publica
static char relato[4096];
static char ultimoRelato[4096];     // o ultimo, que fica depois de sair do filme (Enviar registro)
static char tituloAtual[64];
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

static void disparar(unsigned g);
static void publicar(unsigned g, const CleanItem *v, int n, int e, const char *json) {
  int vale_ = 0;
  CleanCorrecao c[CLEAN_COR_MAX];
  int nc = json ? clean_correcoes(json, c, CLEAN_COR_MAX) : 0;
  pthread_mutex_lock(&trava);
  if (g == geracao) {
    if (n > CLEAN_MAX) n = CLEAN_MAX;
    if (n > 0) { memcpy(itens, v, sizeof *v * (size_t)n); memcpy(brutos, v, sizeof *v * (size_t)n); }
    nItens = nBrutos = n < 0 ? 0 : n; estado = e;
    rodadas = 0; versaoBase++;        // tempos do servidor de novo ate a proxima rodada
    nCor = nc; if (nc) memcpy(cors, c, sizeof *c * (size_t)nc);
    vale_ = nBrutos > 0;
  }
  pthread_mutex_unlock(&trava);
  if (vale_) disparar(g);
}
static int vale(unsigned g) { int v; pthread_mutex_lock(&trava); v = (g == geracao); pthread_mutex_unlock(&trava); return v; }

typedef struct { char url[1024], nome[64]; unsigned g; } Pedido;

// Uma tentativa: 1 quando terminou (lista nova ou "sem cenas"), 0 quando falhou
static int tentar(Pedido *p, CleanItem *v) {
  char *corpo = NULL; int status = 0;
  if (buscar) buscar(p->url, &corpo, &status);
  if (status >= 200 && status <= 299 && corpo) {
    int n = clean_extrair(corpo, v, CLEAN_MAX);
    if (n >= 0) { salvar(p->nome, corpo); publicar(p->g, v, n, CLEAN_OK, corpo); free(corpo); return 1; }
  } else if (status == 404) { free(corpo); publicar(p->g, v, 0, CLEAN_OK, NULL); return 1; }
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
    if (n >= 0) publicar(p->g, v, n, CLEAN_SALVO, salvo);
    free(salvo);
    if (n < 0) {
      publicar(p->g, v, 0, CLEAN_FALHOU, NULL);
      for (int i = 0; i < CLEAN_TENTATIVAS && vale(p->g); i++) {
        usleep(intervaloMs * 1000u);
        if (!vale(p->g) || tentar(p, v)) break;
      }
    }
  }
  free(v); free(p);
  return NULL;
}

// === STAGE 2a: POR CADA ITEM NESTA COPIA =====================================================
static void limparGeracaoLocked(void) {
  nBrutos = nCor = 0; free(localFalas); localFalas = NULL; nLocal = 0; localFonte[0] = 0;
  durLocal = 0; chaveCopia[0] = 0; temAprendido = 0; aprendido = 0; rodadas = movido = 0; relato[0] = 0;
}

// Impressoes digitais baixadas nesta sessao (nunca mudam). Sem despejo: os ponteiros ficam validos.
#define CLEAN_REFS_MAX 64
static pthread_mutex_t travaRefs = PTHREAD_MUTEX_INITIALIZER;
static struct { char id[17]; CleanRef ref; } refsCache[CLEAN_REFS_MAX];
static int nRefsCache;
static unsigned refsGeracao;
// Uma rodada por vez (travaPos) e os ponteiros so vivem dentro dela: a cada titulo novo o
// cache recomeca, entao ele nunca enche numa sessao longa.
static void refsNovoTitulo(unsigned g) {
  pthread_mutex_lock(&travaRefs);
  if (refsGeracao != g) {
    for (int i = 0; i < nRefsCache; i++) free(refsCache[i].ref.falas);
    nRefsCache = 0; refsGeracao = g;
  }
  pthread_mutex_unlock(&travaRefs);
}
static const CleanRef *obterRef(const char *b, const char *id) {
  pthread_mutex_lock(&travaRefs);
  for (int i = 0; i < nRefsCache; i++) if (!strcmp(refsCache[i].id, id)) { pthread_mutex_unlock(&travaRefs); return &refsCache[i].ref; }
  pthread_mutex_unlock(&travaRefs);
  char url[600]; size_t lb = strlen(b);
  snprintf(url, sizeof url, "%.*s/api/refs/%s", (int)(lb && b[lb - 1] == '/' ? lb - 1 : lb), b, id);
  char *corpo = NULL; int status = 0;
  if (buscar) buscar(url, &corpo, &status);
  CleanRef r; int ok = status >= 200 && status <= 299 && corpo && clean_ref_extrair(corpo, &r);
  free(corpo);
  if (!ok) return NULL;
  const CleanRef *out = NULL;
  pthread_mutex_lock(&travaRefs);
  for (int i = 0; i < nRefsCache && !out; i++) if (!strcmp(refsCache[i].id, id)) out = &refsCache[i].ref;
  if (!out && nRefsCache < CLEAN_REFS_MAX) { memcpy(refsCache[nRefsCache].id, id, 17); refsCache[nRefsCache].ref = r; out = &refsCache[nRefsCache++].ref; r.falas = NULL; }
  pthread_mutex_unlock(&travaRefs);
  free(r.falas);     // ja estava (outro fio baixou junto) ou cache cheio: esta copia sobra
  return out;        // cache cheio: NULL (o item fica como no stage 1)
}

// Deslocamento aprendido por copia: "<chave> <ms>" por linha, o mais novo primeiro
static pthread_mutex_t travaDesloc = PTHREAD_MUTEX_INITIALIZER;
static int lerDesloc(const char *chave, long *ms) {
  int achou = 0; size_t k = strlen(chave);
  pthread_mutex_lock(&travaDesloc);
  char *s = dados_ler(CLEAN_DESLOC), *resto = NULL;
  for (char *l = s ? strtok_r(s, "\n", &resto) : NULL; l && !achou; l = strtok_r(NULL, "\n", &resto))
    if (!strncmp(l, chave, k) && l[k] == ' ') { *ms = strtol(l + k + 1, NULL, 10); achou = 1; }
  free(s);
  pthread_mutex_unlock(&travaDesloc);
  return achou;
}
static void gravarDesloc(const char *chave, long ms) {
  size_t k = strlen(chave);
  pthread_mutex_lock(&travaDesloc);
  char *s = dados_ler(CLEAN_DESLOC), *resto = NULL;
  size_t cap = k + 32 + (s ? strlen(s) : 0) + 1;
  char *novo = malloc(cap);
  if (novo) {
    int n = snprintf(novo, cap, "%s %ld\n", chave, ms), linhas = 1;
    for (char *l = s ? strtok_r(s, "\n", &resto) : NULL; l && linhas < CLEAN_DESLOC_MAX; l = strtok_r(NULL, "\n", &resto)) {
      if (!*l || (!strncmp(l, chave, k) && l[k] == ' ')) continue;
      n += snprintf(novo + n, cap - (size_t)n, "%s\n", l); linhas++;
    }
    dados_gravar(CLEAN_DESLOC, novo);
    free(novo);
  }
  free(s);
  pthread_mutex_unlock(&travaDesloc);
}

static const char *comoTexto(int c) {
  switch (c) {
    case CLEAN_COMO_DIGITAL: return "by fingerprint";
    case CLEAN_COMO_CORRECAO: return "by shared correction";
    case CLEAN_COMO_QUADROS: return "by frame rate";
    case CLEAN_COMO_EMPRESTADO: return "borrowed from nearby scenes";
    case CLEAN_COMO_APRENDIDO: return "shift learned last time";
    default: return "not moved";
  }
}
static void tempo(char *d, size_t n, long ms) { ms /= 1000; snprintf(d, n, "%ld:%02ld:%02ld", ms / 3600, ms / 60 % 60, ms % 60); }

// Uma rodada de cada vez (travaPos); cada uma tira a foto do estado ao comecar, entao a ultima
// usa o mais novo. So publica se o titulo ainda e o mesmo.
static pthread_mutex_t travaPos = PTHREAD_MUTEX_INITIALIZER;
static void posicionar(unsigned g) {
  CleanItem *v = malloc(sizeof *v * CLEAN_MAX); unsigned char como[CLEAN_MAX];
  CleanCorrecao c[CLEAN_COR_MAX]; CleanFala *loc = NULL; CleanRef local = { 0 };
  char b[512], chave[64], fonte[16], tit[64]; int n, nc, tem; long ap, dur; unsigned ver;
  if (!v) return;
  pthread_mutex_lock(&trava);
  // Sem a duracao desta copia nao ha quadros: o player segue com os tempos do servidor e a
  // escala do stage 1 ate ela chegar (cleanstream_duracao refaz a rodada)
  if (g != geracao || nBrutos <= 0 || durLocal <= 0) { pthread_mutex_unlock(&trava); free(v); return; }
  ver = versaoBase;
  n = nBrutos; memcpy(v, brutos, sizeof *v * (size_t)n);
  nc = nCor; memcpy(c, cors, sizeof *c * (size_t)nc);
  if (nLocal > 0 && (loc = malloc(sizeof *loc * (size_t)nLocal))) { memcpy(loc, localFalas, sizeof *loc * (size_t)nLocal); local.falas = loc; local.n = nLocal; }
  snprintf(b, sizeof b, "%s", base); snprintf(chave, sizeof chave, "%s", chaveCopia); snprintf(fonte, sizeof fonte, "%s", localFonte);
  tem = temAprendido; ap = aprendido; dur = durLocal;
  snprintf(tit, sizeof tit, "%s", tituloAtual);
  pthread_mutex_unlock(&trava);
  // As impressoes digitais que interessam (itens e correcoes), baixadas uma vez por titulo
  refsNovoTitulo(g);
  CleanRefDe refs[CLEAN_MAX + CLEAN_COR_MAX]; int nr = 0;
  for (int i = 0; i < n + nc; i++) {
    const char *id = i < n ? v[i].ref_id : c[i - n].ref_id;
    int ja = !id[0];
    for (int k = 0; k < nr && !ja; k++) ja = !strcmp(refs[k].ref_id, id);
    if (!ja) { refs[nr].ref_id = id; refs[nr].ref = obterRef(b, id); nr++; }
  }
  CleanItem *orig = malloc(sizeof *orig * (size_t)n);
  if (!orig) { free(v); free(loc); return; }
  memcpy(orig, v, sizeof *v * (size_t)n);
  long med = 0;
  int alin = clean_posicionar(v, n, como, local.n ? &local : NULL, dur, refs, nr, c, nc, tem, ap, &med);
  int mov = 0;
  for (int i = 0; i < n; i++) { long d = labs(v[i].ini_ms - orig[i].ini_ms); if (d > mov) mov = (int)d; }
  char rel[sizeof relato]; int k = snprintf(rel, sizeof rel, "Align %s: this copy %s, %d fingerprint(s), %d correction(s), learned shift %s%ld ms, length %ld s\n",
    tit, local.n ? fonte : "no fingerprint (no built-in subtitle read, no synced subtitle)", nr, nc, tem ? "" : "none ", tem ? ap : 0L, dur / 1000);
  if (local.n) k += snprintf(rel + k, sizeof rel - (size_t)k, "  this copy: %d lines\n", local.n);
  for (int i = 0; i < n && i < 40 && k < (int)sizeof rel - 120; i++) {
    char a[16], d[16]; tempo(a, sizeof a, orig[i].ini_ms); tempo(d, sizeof d, v[i].ini_ms);
    k += snprintf(rel + k, sizeof rel - (size_t)k, "  %s %s -> %s (%s)\n", orig[i].audio ? "word" : "scene", a, d, comoTexto(como[i]));
  }
  pthread_mutex_lock(&trava);
  if (g == geracao && ver == versaoBase) {
    memcpy(itens, v, sizeof *v * (size_t)n); nItens = n;
    rodadas++; movido = mov; memcpy(relato, rel, sizeof rel); memcpy(ultimoRelato, rel, sizeof rel);
  }
  pthread_mutex_unlock(&trava);
  if (alin > 0 && med != CLEAN_SEM_MEDIANA && chave[0] && vale(g)) gravarDesloc(chave, med);
  free(orig); free(v); free(loc);
}
static void *posicionarFio(void *arg) {
  unsigned g = (unsigned)(uintptr_t)arg;
  pthread_mutex_lock(&travaPos);
  if (vale(g)) posicionar(g);
  pthread_mutex_unlock(&travaPos);
  return NULL;
}
static void disparar(unsigned g) {
  pthread_t fio;
  if (pthread_create(&fio, NULL, posicionarFio, (void *)(uintptr_t)g) == 0) pthread_detach(fio);
}
static void dispararAtual(void) {
  pthread_mutex_lock(&trava);
  unsigned g = geracao; int tem = nBrutos > 0;
  pthread_mutex_unlock(&trava);
  if (tem) disparar(g);
}

int cleanstream_quer_local(void) {
  pthread_mutex_lock(&trava);
  int q = nCor > 0;
  for (int i = 0; i < nBrutos && !q; i++) q = brutos[i].ref_id[0] != 0;
  pthread_mutex_unlock(&trava);
  return q;
}
void cleanstream_local(const CleanFala *v, int n, const char *fonte) {
  CleanFala *c = NULL;
  if (n >= CLEAN_REF_MIN_FALAS && v) {
    if (n > CLEAN_REF_MAX_FALAS) n = CLEAN_REF_MAX_FALAS;
    if ((c = malloc(sizeof *c * (size_t)n))) memcpy(c, v, sizeof *c * (size_t)n);
  }
  pthread_mutex_lock(&trava);
  free(localFalas); localFalas = c; nLocal = c ? n : 0;
  snprintf(localFonte, sizeof localFonte, "%s", fonte ? fonte : "");
  pthread_mutex_unlock(&trava);
  dispararAtual();
}
void cleanstream_copia(const char *chave) {
  long ms = 0; int tem = chave && chave[0] && lerDesloc(chave, &ms);
  pthread_mutex_lock(&trava);
  snprintf(chaveCopia, sizeof chaveCopia, "%s", chave ? chave : "");
  temAprendido = tem; aprendido = ms;
  pthread_mutex_unlock(&trava);
  dispararAtual();
}
void cleanstream_nova_copia(const char *chave) {
  long ms = 0; int tem = chave && chave[0] && lerDesloc(chave, &ms);
  pthread_mutex_lock(&trava);
  free(localFalas); localFalas = NULL; nLocal = 0; localFonte[0] = 0; durLocal = 0;
  snprintf(chaveCopia, sizeof chaveCopia, "%s", chave ? chave : "");
  temAprendido = tem; aprendido = ms;
  if (nBrutos > 0) memcpy(itens, brutos, sizeof *itens * (size_t)nBrutos);
  nItens = nBrutos; rodadas = movido = 0; relato[0] = 0; versaoBase++;
  pthread_mutex_unlock(&trava);
}
void cleanstream_duracao(long dur_ms) {
  pthread_mutex_lock(&trava);
  int mudou = dur_ms != durLocal; durLocal = dur_ms;
  pthread_mutex_unlock(&trava);
  if (mudou) dispararAtual();
}
int cleanstream_alinhado(int *movido_ms) {
  pthread_mutex_lock(&trava);
  int r = rodadas; if (movido_ms) *movido_ms = movido;
  pthread_mutex_unlock(&trava);
  return r;
}
int cleanstream_relato(char *dst, size_t n) {
  pthread_mutex_lock(&trava);
  int k = snprintf(dst, n, "%s", relato[0] ? relato : ultimoRelato);
  pthread_mutex_unlock(&trava);
  return k;
}

void cleanstream_pedir(const char *imdb, int t, int e) {
  Pedido *p = calloc(1, sizeof *p);
  if (!p) return;
  pthread_mutex_lock(&trava);
  p->g = ++geracao; nItens = 0;
  limparGeracaoLocked();
  int ok = cleanstream_montar_url(p->url, sizeof p->url, base, imdb, t, e);
  estado = !base[0] ? CLEAN_SEM_SERVIDOR : ok ? CLEAN_CARREGANDO : CLEAN_NADA;
  pthread_mutex_unlock(&trava);
  if (!ok) { free(p); return; }
  char id[64];
  if (t > 0 && e > 0) snprintf(id, sizeof id, "%s:%d:%d", imdb, t, e); else snprintf(id, sizeof id, "%s", imdb);
  pthread_mutex_lock(&trava); snprintf(tituloAtual, sizeof tituloAtual, "%s", id); pthread_mutex_unlock(&trava);
  nomeSalvo(p->nome, sizeof p->nome, id);
  pthread_t fio;
  if (pthread_create(&fio, NULL, trabalhar, p) == 0) pthread_detach(fio); else free(p);
}

void cleanstream_desligar(void) {
  pthread_mutex_lock(&trava);
  ++geracao; nItens = 0; estado = CLEAN_NADA;
  limparGeracaoLocked();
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
