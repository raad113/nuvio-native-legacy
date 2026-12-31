// Nuvio Clean Legacy: a lista de pulos do servidor. Ver cleanstream.h.
#include "cleanstream.h"
#include "dados.h"
#include "cleanalinhar.h"
#include "cleanancoras.h"
#include "cleanpalavras.h"
#include "cleanmarcas.h"
#include "js.h"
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
static char urlAtual[1024], nomeAtual[64];   // o pedido da lista do titulo atual (recarregar depois de uma marca)
static int marcaResultado;
static char base[512] = NV_CLEANSTREAM_URL;
// O app verdadeiro: passe e id desta instalacao (so para o servidor de pulos)
static char provaPasse[600], provaAparelho[80];
static int semQuebra(const char *s) { for (; s && *s; s++) if (*s == '\r' || *s == '\n') return 0; return 1; }
void cleanstream_definir_prova(const char *passe, const char *aparelho) {
  pthread_mutex_lock(&trava);
  snprintf(provaPasse, sizeof provaPasse, "%s", passe && semQuebra(passe) ? passe : "");
  snprintf(provaAparelho, sizeof provaAparelho, "%s", aparelho && semQuebra(aparelho) ? aparelho : "");
  pthread_mutex_unlock(&trava);
}
const char *cleanstream_base(void) { return base; }
// The editor key (Settings > Nuvio Clean > Editor key): marks, votes and "not a scene" answers
// count for everyone at once. Only to the skip server; never logged.
static char editorChave[120];
static int editorValida(const char *k) {
  if (!k) return 0;
  for (; *k; k++) if (!((*k >= 'a' && *k <= 'z') || (*k >= 'A' && *k <= 'Z') || (*k >= '0' && *k <= '9') || *k == '-' || *k == '_')) return 0;
  return 1;
}
void cleanstream_definir_editor(const char *chave) {
  pthread_mutex_lock(&trava);
  snprintf(editorChave, sizeof editorChave, "%s", chave && editorValida(chave) ? chave : "");
  pthread_mutex_unlock(&trava);
}
int cleanstream_editor(void) {
  int v;
  pthread_mutex_lock(&trava); v = editorChave[0] != 0; pthread_mutex_unlock(&trava);
  return v;
}
static int doServidorBase(const char *url) {
  size_t lb = strlen(base);
  while (lb && base[lb - 1] == '/') lb--;
  return lb && url && !strncmp(url, base, lb) && (url[lb] == '/' || url[lb] == 0 || url[lb] == '?');
}
int cleanstream_cabecalho_editor(const char *url, char *d, size_t n) {
  int r = 0;
  if (d && n) d[0] = 0;
  pthread_mutex_lock(&trava);
  if (d && n && editorChave[0] && doServidorBase(url)) { snprintf(d, n, "X-CleanStream-Editor: %s", editorChave); r = 1; }
  pthread_mutex_unlock(&trava);
  return r;
}
int cleanstream_cabecalhos(const char *url, char *d1, size_t n1, char *d2, size_t n2) {
  int n = 0;
  if (d1 && n1) d1[0] = 0;
  if (d2 && n2) d2[0] = 0;
  pthread_mutex_lock(&trava);
  size_t lb = strlen(base);
  while (lb && base[lb - 1] == '/') lb--;
  // Exatamente o servidor: o endereco e depois "/" (um host que so comeca igual nao vale)
  int doServidor = lb && url && !strncmp(url, base, lb) && (url[lb] == '/' || url[lb] == 0 || url[lb] == '?');
  if (doServidor && provaAparelho[0] && d1) { snprintf(d1, n1, "X-CleanStream-Device: %s", provaAparelho); n++; }
  if (doServidor && provaPasse[0] && d2) { snprintf(d2, n2, "X-CleanStream-Token: %s", provaPasse); n++; }
  pthread_mutex_unlock(&trava);
  return n;
}

// Stage 2b: as ancoras da lista, a legenda inglesa (com contagem de uso: a rodada a segura) e os
// mudos dela nesta copia
#define CLEAN_ANC_MAX 2000
#define CLEAN_MUDOS_MAX 3000
#define CLEAN_ING_MAX_BYTES (3L * 1024L * 1024L)
typedef struct { int usos; unsigned g; CleanFrase *f; int n; CleanRef ref; char origem[16]; } Ingles;
static CleanAncora *ancs; static int nAncs;
#define CLEAN_IA_MAX 200
#define CLEAN_IA_DUR_MS 1500L
static CleanItem iaBrutos[CLEAN_IA_MAX]; static int nIa;
static struct { char ref[17]; long a, b; } iaEnviadas[64]; static int nIaEnviadas;
static Ingles *ing;                  // a do titulo atual (g == geracao), ou NULL
static int ingUrlDoPlayer;           // o player deu uma legenda inglesa: o OpenSubtitles nao a troca
static CleanMudo *mudos; static int nMudos;
static int mudosLigado = 1;
static char ingEstado[96];
#ifndef NV_CLEANSTREAM_TESTE
#include "legenda.h"
// No app a legenda baixada e lida por legenda.c (SRT/VTT/ASS, UTF-16, Windows-1252...)
static int lerLegendaApp(const char *bytes, long n, CleanFrase **out) {
  LegendaDocumentoInfo info; memset(&info, 0, sizeof info);
  snprintf(info.idioma, sizeof info.idioma, "en"); snprintf(info.origem, sizeof info.origem, "nuvioclean-english");
  snprintf(info.identidade, sizeof info.identidade, "nuvioclean-english"); info.flags = LEGENDA_DOC_COMPLETO;
  LegendaDocumento *doc = legenda_documento_bytes(bytes, n, &info);
  int nc = 0, k = 0;
  const LegendaCue *c = doc ? legenda_documento_dados(doc, &nc) : NULL;
  CleanFrase *v = nc > 0 ? malloc(sizeof *v * (size_t)nc) : NULL;
  for (int i = 0; v && i < nc; i++) {
    long a = (long)(c[i].inicio * 1000.0 + 0.5), z = (long)(c[i].fim * 1000.0 + 0.5);
    if (a < 0 || z <= a) continue;
    char *t = strdup(c[i].texto);
    if (t) v[k++] = (CleanFrase){ a, z, t };
  }
  if (doc) legenda_documento_liberar(doc);
  *out = v;
  return k;
}
static int (*leitor)(const char *, long, CleanFrase **) = lerLegendaApp;
#else
static int (*leitor)(const char *, long, CleanFrase **);
#endif
static unsigned intervaloMs = 60000;
#ifdef NV_CLEANSTREAM_TESTE
static int ligadoCache = -1;
#endif

#ifndef NV_CLEANSTREAM_TESTE
static int buscarPadrao(const char *url, char **corpo, int *status) {
  RedePedido q; RedeResposta r; int ok;
  memset(&q, 0, sizeof q); memset(&r, 0, sizeof r);
  char c1[300], c2[700], c3[160]; const char *cab[4] = { NULL, NULL, NULL, NULL }; int nc = 0;
  if (cleanstream_cabecalhos(url, c1, sizeof c1, c2, sizeof c2) > 0) { if (c1[0]) cab[nc++] = c1; if (c2[0]) cab[nc++] = c2; }
  if (cleanstream_cabecalho_editor(url, c3, sizeof c3)) cab[nc++] = c3;
  q.url = url; q.seguir = 1; q.prazo_ms = 12000; if (nc) q.cabecalhos = cab;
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
  CleanAncora *a = json ? malloc(sizeof *a * CLEAN_ANC_MAX) : NULL;
  int na = a ? clean_ancoras_extrair(json, a, CLEAN_ANC_MAX) : 0;
  CleanItem *ia = json ? malloc(sizeof *ia * CLEAN_IA_MAX) : NULL;
  int ni = ia ? clean_ia_extrair(json, ia, CLEAN_IA_MAX) : 0;
  pthread_mutex_lock(&trava);
  if (g == geracao) {
    nIa = ni; if (ni) memcpy(iaBrutos, ia, sizeof *ia * (size_t)ni);
    free(ancs); ancs = na ? a : NULL; nAncs = na; if (na) a = NULL;
    if (n > CLEAN_MAX) n = CLEAN_MAX;
    if (n > 0) { memcpy(itens, v, sizeof *v * (size_t)n); memcpy(brutos, v, sizeof *v * (size_t)n); }
    nItens = nBrutos = n < 0 ? 0 : n; estado = e;
    rodadas = 0; versaoBase++;        // tempos do servidor de novo ate a proxima rodada
    nCor = nc; if (nc) memcpy(cors, c, sizeof *c * (size_t)nc);
    vale_ = nBrutos > 0 || nIa > 0;
  }
  pthread_mutex_unlock(&trava);
  free(a); free(ia);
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
static void ingSoltarLocked(Ingles *x) {
  if (!x || --x->usos > 0) return;
  for (int i = 0; i < x->n; i++) free((char *)x->f[i].texto);
  free(x->f); free(x->ref.falas); free(x);
}
static void limparGeracaoLocked(void) {
  free(ancs); ancs = NULL; nAncs = 0; nIa = 0; nIaEnviadas = 0;
  if (ing) { ingSoltarLocked(ing); ing = NULL; }
  free(mudos); mudos = NULL; nMudos = 0; ingUrlDoPlayer = 0; ingEstado[0] = 0;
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
  // Poucas falas: sem impressao digital, mas a duracao da copia marcada serve (cenas da IA)
  if (!ok && status >= 200 && status <= 299 && corpo) {
    double d = js_num(corpo, NULL, "durationMs", 0);
    if (d > 0) { memset(&r, 0, sizeof r); r.dur_ms = (long)d; ok = 1; }
  }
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
    case CLEAN_COMO_DIALOGO: return "by dialogue";
    default: return "not moved";
  }
}
static void tempo(char *d, size_t n, long ms) { ms /= 1000; snprintf(d, n, "%ld:%02ld:%02ld", ms / 3600, ms / 60 % 60, ms % 60); }

// Uma rodada de cada vez (travaPos); cada uma tira a foto do estado ao comecar, entao a ultima
// usa o mais novo. So publica se o titulo ainda e o mesmo.
static pthread_mutex_t travaPos = PTHREAD_MUTEX_INITIALIZER;

// Stage 2b: tempo dos dados -> legenda inglesa (ancoras) -> esta copia (falas)
typedef struct { CleanAncMatch *m; const CleanRef *local, *eng; int temFilme; CleanTransf filme; } MapaDlg;
static long ingParaLocal(const MapaDlg *d, long te) {
  CleanTransf b;
  if (clean_transf_em(d->local, d->eng, te, &b)) return clean_transf_aplicar(b, te);
  return d->temFilme ? clean_transf_aplicar(d->filme, te) : -1;
}
static long mapaDlg(void *u, long t) {
  MapaDlg *d = u; CleanTransf a;
  if (!d->m || !clean_ancoras_transf(d->m, t, &a)) return -1;
  return ingParaLocal(d, clean_transf_aplicar(a, t));
}

static int cmpMudo(const void *a, const void *b) {
  long x = ((const CleanMudo *)a)->ini_ms, y = ((const CleanMudo *)b)->ini_ms; return x < y ? -1 : x > y;
}
static void posicionar(unsigned g) {
  CleanItem *v = malloc(sizeof *v * CLEAN_MAX); unsigned char como[CLEAN_MAX];
  CleanCorrecao c[CLEAN_COR_MAX]; CleanFala *loc = NULL; CleanRef local = { 0 };
  char b[512], chave[64], fonte[16], tit[64]; int n, nc, tem, na = 0, querMudos; long ap, dur; unsigned ver;
  CleanAncora *an = NULL; Ingles *en = NULL;
  if (!v) return;
  pthread_mutex_lock(&trava);
  if (g != geracao) { pthread_mutex_unlock(&trava); free(v); return; }
  ver = versaoBase;
  // Sem a duracao desta copia nao ha quadros: os itens seguem com os tempos do servidor e a
  // escala do stage 1 ate ela chegar (cleanstream_duracao refaz a rodada). Os mudos da legenda
  // inglesa so precisam das falas desta copia.
  n = durLocal > 0 ? nBrutos : 0; if (n > 0) memcpy(v, brutos, sizeof *v * (size_t)n);
  nc = nCor; memcpy(c, cors, sizeof *c * (size_t)nc);
  if (nLocal > 0 && (loc = malloc(sizeof *loc * (size_t)nLocal))) { memcpy(loc, localFalas, sizeof *loc * (size_t)nLocal); local.falas = loc; local.n = nLocal; }
  snprintf(b, sizeof b, "%s", base); snprintf(chave, sizeof chave, "%s", chaveCopia); snprintf(fonte, sizeof fonte, "%s", localFonte);
  tem = temAprendido; ap = aprendido; dur = durLocal;
  snprintf(tit, sizeof tit, "%s", tituloAtual);
  if (ing && ing->g == g) { en = ing; en->usos++; }
  if (en && nAncs > 0 && (an = malloc(sizeof *an * (size_t)nAncs))) { memcpy(an, ancs, sizeof *an * (size_t)nAncs); na = nAncs; }
  querMudos = mudosLigado;
  CleanItem ia[CLEAN_IA_MAX]; int ni = durLocal > 0 ? nIa : 0;
  if (ni > 0) memcpy(ia, iaBrutos, sizeof *ia * (size_t)ni);
  char estIng[sizeof ingEstado]; snprintf(estIng, sizeof estIng, "%s", ingEstado);
  pthread_mutex_unlock(&trava);
  if (n <= 0 && ni <= 0 && !(en && local.n)) {
    pthread_mutex_lock(&trava); if (en) ingSoltarLocked(en); pthread_mutex_unlock(&trava);
    free(v); free(loc); free(an); return;
  }
  // O dialogo: so com a legenda inglesa E as falas desta copia
  MapaDlg md = { 0 }; CleanDialogo dlg = { mapaDlg, &md }; int usaDlg = 0;
  if (en && local.n) {
    md.local = &local; md.eng = &en->ref;
    md.temFilme = clean_transf_filme(&local, &en->ref, &md.filme);
    if (na) { md.m = clean_ancoras_casar(an, na, en->f, en->n); usaDlg = md.m != NULL; }
  }
  // As impressoes digitais que interessam (itens e correcoes), baixadas uma vez por titulo
  refsNovoTitulo(g);
  CleanRefDe refs[CLEAN_MAX + CLEAN_COR_MAX + CLEAN_IA_MAX]; int nr = 0;
  for (int i = 0; i < n + nc + ni && nr < (int)(sizeof refs / sizeof *refs); i++) {
    const char *id = i < n ? v[i].ref_id : i < n + nc ? c[i - n].ref_id : ia[i - n - nc].ref_id;
    int ja = !id[0];
    for (int k = 0; k < nr && !ja; k++) ja = !strcmp(refs[k].ref_id, id);
    if (!ja) { refs[nr].ref_id = id; refs[nr].ref = obterRef(b, id); nr++; }
  }
  CleanItem *orig = malloc(sizeof *orig * (size_t)(n > 0 ? n : 1));
  if (!orig) { free(v); free(loc); free(an); clean_ancoras_liberar(md.m); pthread_mutex_lock(&trava); if (en) ingSoltarLocked(en); pthread_mutex_unlock(&trava); return; }
  if (n > 0) memcpy(orig, v, sizeof *v * (size_t)n);
  long med = 0; int alin = 0, mov = 0;
  if (n > 0) {
    alin = clean_posicionar_dlg(v, n, como, local.n ? &local : NULL, dur, refs, nr, c, nc, tem, ap, usaDlg ? &dlg : NULL, &med);
    for (int i = 0; i < n; i++) { long d = labs(v[i].ini_ms - orig[i].ini_ms); if (d > mov) mov = (int)d; }
  }
  // As cenas da IA de outras TVs: impressao digital, senao quadros, senao como estao quando as
  // duracoes diferem ate 1,5 s; as outras ficam de fora
  int niOk = 0, niFora = 0;
  if (ni > 0) {
    unsigned char comoIa[CLEAN_IA_MAX]; long medIa = 0;
    clean_posicionar(ia, ni, comoIa, local.n ? &local : NULL, dur, refs, nr, NULL, 0, 0, 0, &medIa);
    for (int i = 0; i < ni; i++) {
      int fica = comoIa[i] == CLEAN_COMO_DIGITAL || comoIa[i] == CLEAN_COMO_QUADROS;
      if (!fica) {
        const CleanRef *r = NULL;
        for (int k2 = 0; k2 < nr && !r; k2++) if (!strcmp(refs[k2].ref_id, ia[i].ref_id)) r = refs[k2].ref;
        fica = r && r->dur_ms > 0 && labs(r->dur_ms - dur) <= CLEAN_IA_DUR_MS;
      }
      if (fica && n + niOk < CLEAN_MAX) ia[niOk++] = ia[i]; else niFora++;
    }
  }
  // Os palavroes da legenda inglesa, nos tempos desta copia
  // Revisao: o deslocamento do filme inteiro primeiro (barato); sem ele, um alinhamento por
  // minuto de legenda (clean_transf_em e caro: rodava duas vezes por palavra). Inicio e fim da
  // mesma palavra pela mesma medida. Depois ordena e junta: medidas vizinhas podem pular.
  CleanMudo *mu = NULL; int nmu = 0;
  if (en && local.n && querMudos && (mu = malloc(sizeof *mu * CLEAN_MUDOS_MAX))) {
    int k = clean_palavras_mudos(en->f, en->n, "", mu, CLEAN_MUDOS_MAX);
    long baldeMin = -1; int baldeOk = 0; CleanTransf baldeT = { 1.0, 0 };
    for (int i = 0; i < k; i++) {
      CleanTransf t; int ok = 0;
      if (md.temFilme) { t = md.filme; ok = 1; }
      else {
        long b = mu[i].ini_ms / 60000L;
        if (b != baldeMin) { baldeMin = b; baldeOk = clean_transf_em(&local, &en->ref, b * 60000L + 30000L, &baldeT); }
        t = baldeT; ok = baldeOk;
      }
      if (!ok) continue;
      long a = clean_transf_aplicar(t, mu[i].ini_ms), z = clean_transf_aplicar(t, mu[i].fim_ms);
      if (z <= a) continue;
      mu[nmu].ini_ms = a; mu[nmu].fim_ms = z; nmu++;
    }
    qsort(mu, (size_t)nmu, sizeof *mu, cmpMudo);
    int w = 0;
    for (int i = 0; i < nmu; i++) {
      if (w && mu[i].ini_ms <= mu[w - 1].fim_ms) { if (mu[i].fim_ms > mu[w - 1].fim_ms) mu[w - 1].fim_ms = mu[i].fim_ms; }
      else mu[w++] = mu[i];
    }
    nmu = w;
  }
  char rel[sizeof relato]; int k = snprintf(rel, sizeof rel, "Align %s: this copy %s, %d fingerprint(s), %d correction(s), learned shift %s%ld ms, length %ld s\n",
    tit, local.n ? fonte : "no fingerprint (no built-in subtitle read, no synced subtitle)", nr, nc, tem ? "" : "none ", tem ? ap : 0L, dur / 1000);
  if (local.n) k += snprintf(rel + k, sizeof rel - (size_t)k, "  this copy: %d lines\n", local.n);
  if (en) k += snprintf(rel + k, sizeof rel - (size_t)k, "  English subtitle (%s): %d lines, %s, dialogue words %d (%d found in it), %d muted word(s) on this copy\n",
    en->origem, en->n, !local.n ? "not lined up (no lines of this copy yet)" : md.temFilme ? "lined up" : "lined up near each scene only",
    na, clean_ancoras_pares(md.m), nmu);
  else if (estIng[0]) k += snprintf(rel + k, sizeof rel - (size_t)k, "  English subtitle: %s\n", estIng);
  if (ni > 0) k += snprintf(rel + k, sizeof rel - (size_t)k, "  Shared AI scenes: %d (placed %d, left out %d)\n", ni, niOk, niFora);
  for (int i = 0; i < n && i < 40 && k < (int)sizeof rel - 120; i++) {
    char a[16], d[16]; tempo(a, sizeof a, orig[i].ini_ms); tempo(d, sizeof d, v[i].ini_ms);
    k += snprintf(rel + k, sizeof rel - (size_t)k, "  %s %s -> %s (%s)\n", orig[i].audio ? "word" : "scene", a, d, comoTexto(como[i]));
  }
  pthread_mutex_lock(&trava);
  if (g == geracao && ver == versaoBase) {
    if (n > 0) { memcpy(itens, v, sizeof *v * (size_t)n); movido = mov; }
    if (niOk > 0) memcpy(itens + n, ia, sizeof *ia * (size_t)niOk);
    if (n > 0 || ni > 0) nItens = n + niOk;
    if (en && local.n && querMudos) { free(mudos); mudos = mu; nMudos = nmu; mu = NULL; }
    rodadas++; memcpy(relato, rel, sizeof rel); memcpy(ultimoRelato, rel, sizeof rel);
  }
  if (en) ingSoltarLocked(en);
  pthread_mutex_unlock(&trava);
  if (alin > 0 && med != CLEAN_SEM_MEDIANA && chave[0] && vale(g)) gravarDesloc(chave, med);
  clean_ancoras_liberar(md.m);
  free(mu); free(orig); free(v); free(loc); free(an);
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
  unsigned g = geracao; int tem = nBrutos > 0 || nIa > 0 || (ing && ing->g == geracao);
  pthread_mutex_unlock(&trava);
  if (tem) disparar(g);
}

int cleanstream_quer_local(void) {
  pthread_mutex_lock(&trava);
  int q = nCor > 0 || nAncs > 0 || mudosLigado;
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
  free(mudos); mudos = NULL; nMudos = 0;   // eram nos tempos da copia anterior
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

// === STAGE 2b: A LEGENDA INGLESA EM SEGUNDO PLANO ==============================================
#define CLEAN_OPENSUBS "https://opensubtitles-v3.strem.io/subtitles"
void cleanstream_definir_leitor(int (*f)(const char *, long, CleanFrase **)) { leitor = f; }
void cleanstream_mudos_ligado(int l) {
  pthread_mutex_lock(&trava); int mudou = mudosLigado != !!l; mudosLigado = !!l;
  if (!l) { free(mudos); mudos = NULL; nMudos = 0; }
  pthread_mutex_unlock(&trava);
  if (mudou && l) dispararAtual();
}
int cleanstream_mudos_legenda(CleanMudo *out, int max) {
  pthread_mutex_lock(&trava);
  int n = nMudos < max ? nMudos : max;
  if (n > 0 && out) memcpy(out, mudos, sizeof *out * (size_t)n);
  pthread_mutex_unlock(&trava);
  return n;
}
static void ingEstadoDe(unsigned g, const char *txt) {
  pthread_mutex_lock(&trava);
  if (g == geracao && !ing) snprintf(ingEstado, sizeof ingEstado, "%s", txt);
  pthread_mutex_unlock(&trava);
  printf("[nuvioclean] English subtitle: %s\n", txt); fflush(stdout);
}
static int cmpFalaIni(const void *a, const void *b) {
  long x = ((const CleanFala *)a)->ini, y = ((const CleanFala *)b)->ini; return x < y ? -1 : x > y;
}
// Baixa e le uma legenda; 1 quando ficou (do titulo `g`)
static int ingBaixar(unsigned g, const char *url, const char *origem, int doPlayer) {
  char *corpo = NULL; int status = 0;
  if (buscar) buscar(url, &corpo, &status);
  if (status < 200 || status > 299 || !corpo) { free(corpo); ingEstadoDe(g, "couldn't download"); return 0; }
  long nb = (long)strlen(corpo);
  if (nb > CLEAN_ING_MAX_BYTES) { free(corpo); ingEstadoDe(g, "too big (over 3 MB)"); return 0; }
  CleanFrase *f = NULL; int n = leitor ? leitor(corpo, nb, &f) : 0;
  free(corpo);
  if (n < CLEAN_REF_MIN_FALAS) {
    for (int i = 0; i < n; i++) free((char *)f[i].texto);
    free(f); ingEstadoDe(g, "couldn't read it (too few lines)"); return 0;
  }
  Ingles *x = calloc(1, sizeof *x);
  CleanFala *fl = malloc(sizeof *fl * (size_t)n);
  if (!x || !fl) { for (int i = 0; i < n; i++) free((char *)f[i].texto); free(f); free(x); free(fl); return 0; }
  for (int i = 0; i < n; i++) { fl[i].ini = f[i].ini; fl[i].fim = f[i].fim; }
  qsort(fl, (size_t)n, sizeof *fl, cmpFalaIni);
  x->usos = 1; x->g = g; x->f = f; x->n = n;
  x->ref.falas = fl; x->ref.n = n > CLEAN_REF_MAX_FALAS ? CLEAN_REF_MAX_FALAS : n; x->ref.dur_ms = 0;
  snprintf(x->origem, sizeof x->origem, "%s", origem);
  int ficou = 0;
  pthread_mutex_lock(&trava);
  if (g == geracao && (doPlayer || !ingUrlDoPlayer)) {
    if (ing) ingSoltarLocked(ing);
    ing = x; x = NULL; ficou = 1; ingEstado[0] = 0;
    if (doPlayer) ingUrlDoPlayer = 1;
  }
  if (x) ingSoltarLocked(x);
  pthread_mutex_unlock(&trava);
  if (ficou) { printf("[nuvioclean] English subtitle: %d lines (%s)\n", n, origem); fflush(stdout); dispararAtual(); }
  return ficou;
}
typedef struct { unsigned g; char lista[900], url[1024]; } PedidoIng;
static void *ingFio(void *arg) {
  PedidoIng *p = arg;
  if (p->url[0]) { ingBaixar(p->g, p->url, "player", 1); free(p); return NULL; }
  char *corpo = NULL; int status = 0;
  if (buscar) buscar(p->lista, &corpo, &status);
  char achada[1024] = "";
  if (status >= 200 && status <= 299 && corpo)
    for (const char *e = js_array(corpo, NULL, "subtitles"); e && !achada[0]; e = js_prox(js_fim(e))) {
      const char *fim = js_fim(e); char lang[16] = "", u[1024] = "";
      if (!fim || *e != '{') break;
      js_texto(e, fim + 1, "lang", lang, sizeof lang);
      if ((!strcmp(lang, "eng") || !strcmp(lang, "en")) && js_texto(e, fim + 1, "url", u, sizeof u) && u[0]) snprintf(achada, sizeof achada, "%s", u);
    }
  free(corpo);
  int vale_; pthread_mutex_lock(&trava); vale_ = p->g == geracao && !ingUrlDoPlayer; pthread_mutex_unlock(&trava);
  if (!vale_) { free(p); return NULL; }
  if (!achada[0]) ingEstadoDe(p->g, status >= 200 && status <= 299 ? "none in English on OpenSubtitles" : "OpenSubtitles didn't answer");
  else ingBaixar(p->g, achada, "OpenSubtitles", 0);
  free(p);
  return NULL;
}
static void ingDisparar(PedidoIng *p) {
  pthread_t fio;
  if (pthread_create(&fio, NULL, ingFio, p) == 0) pthread_detach(fio); else free(p);
}
void cleanstream_ingles_pedir(const char *imdb, int t, int e, const char *extras) {
  if (!idValido(imdb)) return;
  PedidoIng *p = calloc(1, sizeof *p);
  if (!p) return;
  pthread_mutex_lock(&trava); p->g = geracao; pthread_mutex_unlock(&trava);
  char id[64];
  if (t > 0 && e > 0) snprintf(id, sizeof id, "series/%s:%d:%d", imdb, t, e); else snprintf(id, sizeof id, "movie/%s", imdb);
  snprintf(p->lista, sizeof p->lista, "%s/%s%s%s.json", CLEAN_OPENSUBS, id, extras && extras[0] ? "/" : "", extras && extras[0] ? extras : "");
  ingDisparar(p);
}
void cleanstream_ingles_url(const char *url) {
  if (!url || strncmp(url, "http", 4)) return;
  PedidoIng *p = calloc(1, sizeof *p);
  if (!p) return;
  pthread_mutex_lock(&trava); p->g = geracao; pthread_mutex_unlock(&trava);
  snprintf(p->url, sizeof p->url, "%s", url);
  ingDisparar(p);
}

// === "Nao e cena" numa cena da IA de outras TVs ==============================================
#ifndef NV_CLEANSTREAM_TESTE
static int enviarPadrao(const char *url, const char *corpo, char **resposta) {
  char c1[300], c2[700], c3[160]; const char *cab[5] = { "Content-Type: application/json", NULL, NULL, NULL, NULL }; int nc = 1;
  if (cleanstream_cabecalhos(url, c1, sizeof c1, c2, sizeof c2) > 0) { if (c1[0]) cab[nc++] = c1; if (c2[0]) cab[nc++] = c2; }
  if (cleanstream_cabecalho_editor(url, c3, sizeof c3)) cab[nc++] = c3;
  RedePedido q; RedeResposta r; memset(&q, 0, sizeof q); memset(&r, 0, sizeof r);
  q.metodo = "POST"; q.url = url; q.cabecalhos = cab; q.corpo = corpo; q.n_corpo = strlen(corpo); q.prazo_ms = 15000; q.seguir = 1;
  int ok = rede_pedir(&q, &r), st = ok ? r.status : 0;
  // Why, never where: the owner's "Could not share the scene" (25 December 2026) left nothing in the log
  if (!ok || st >= 500) { printf("[nuvioclean] send failed: error %d, curl %d, HTTP %d, %u ms, %zu bytes\n", (int)r.erro, r.curl_erro, r.status, (unsigned)r.ms, strlen(corpo)); fflush(stdout); }
  if (resposta) { *resposta = NULL; if (ok && r.corpo) { *resposta = r.corpo; r.corpo = NULL; } }
  rede_resposta_limpar(&r);
  return st;
}
static int (*enviar)(const char *, const char *, char **) = enviarPadrao;
int cleanstream_enviar(const char *url, const char *corpo, char **resposta) { return enviar(url, corpo, resposta); }
#else
static int (*enviar)(const char *, const char *, char **);
#endif
void cleanstream_definir_envio(int (*f)(const char *, const char *, char **)) { if (f) enviar = f; }
typedef struct { char url[700], corpo[160]; } PedidoErrada;
static void *erradaFio(void *arg) {
  PedidoErrada *p = arg;
  int st = enviar ? enviar(p->url, p->corpo, NULL) : 0;
  printf("[nuvioclean] AI scene reported as not a scene (HTTP %d)\n", st); fflush(stdout);
  free(p);
  return NULL;
}
void cleanstream_ia_errada(const CleanItem *it) {
  if (!it || !it->ia || !clean_ref_id_valido(it->ref_id)) return;
  PedidoErrada *p = calloc(1, sizeof *p);
  if (!p) return;
  pthread_mutex_lock(&trava);
  int ja = 0;
  for (int i = 0; i < nIaEnviadas && !ja; i++) ja = !strcmp(iaEnviadas[i].ref, it->ref_id) && iaEnviadas[i].a == it->srv_ini && iaEnviadas[i].b == it->srv_fim;
  int ok = !ja && base[0] && tituloAtual[0] && nIaEnviadas < 64;
  if (ok) {
    memcpy(iaEnviadas[nIaEnviadas].ref, it->ref_id, 17); iaEnviadas[nIaEnviadas].a = it->srv_ini; iaEnviadas[nIaEnviadas].b = it->srv_fim; nIaEnviadas++;
    char idc[128]; codificar(idc, sizeof idc, tituloAtual);
    size_t lb = strlen(base);
    snprintf(p->url, sizeof p->url, "%.*s/api/ai-scenes/%s/wrong", (int)(lb && base[lb - 1] == '/' ? lb - 1 : lb), base, idc);
    snprintf(p->corpo, sizeof p->corpo, "{\"refId\":\"%s\",\"startMs\":%ld,\"endMs\":%ld}", it->ref_id, it->srv_ini, it->srv_fim);
  }
  pthread_mutex_unlock(&trava);
  if (!ok) { free(p); return; }
  pthread_t fio;
  if (pthread_create(&fio, NULL, erradaFio, p) == 0) pthread_detach(fio); else free(p);
}

// === Marcar uma cena que faltou ===============================================================
static int pos_(char *d, size_t n, size_t *k, const char *fmt, long a, long b) {
  int w = snprintf(d + *k, n - *k, fmt, a, b);
  if (w < 0 || (size_t)w >= n - *k) return 0;
  *k += (size_t)w; return 1;
}
static int txt_(char *d, size_t n, size_t *k, const char *s) {   // texto JSON com aspas e escapes
  if (*k + 2 >= n) return 0;
  d[(*k)++] = '"';
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (*k + 7 >= n) return 0;
    if (c == '"' || c == '\\') { d[(*k)++] = '\\'; d[(*k)++] = (char)c; }
    else if (c < 0x20) *k += (size_t)snprintf(d + *k, n - *k, "\\u%04x", c);
    else d[(*k)++] = (char)c;
  }
  d[(*k)++] = '"'; d[*k] = 0;
  return 1;
}
int clean_marca_json(char *d, size_t n, long ini, long fim, const char *cat, const char *sev, const char *canal,
                     const char *com, const CleanFala *f, int nf, const char *fonte, long dur, const char *copia) {
  size_t k = 0;
  if (!d || n < 16) return -1;
  d[0] = 0;
  if (!pos_(d, n, &k, "{\"startMs\":%ld,\"endMs\":%ld,\"category\":", ini, fim)) return -1;
  if (!txt_(d, n, &k, cat ? cat : "") || k + 16 >= n) return -1;
  k += (size_t)snprintf(d + k, n - k, ",\"severity\":"); if (!txt_(d, n, &k, sev ? sev : "") || k + 16 >= n) return -1;
  k += (size_t)snprintf(d + k, n - k, ",\"channel\":"); if (!txt_(d, n, &k, canal ? canal : "both") || k + 16 >= n) return -1;
  k += (size_t)snprintf(d + k, n - k, ",\"comment\":"); if (!txt_(d, n, &k, com ? com : "") || k + 48 >= n) return -1;
  k += (size_t)snprintf(d + k, n - k, ",\"contributor\":\"nuvio-clean-legacy\"");
  if (f && nf >= CLEAN_REF_MIN_FALAS) {
    if (nf > CLEAN_REF_MAX_FALAS) nf = CLEAN_REF_MAX_FALAS;
    const char *kind = fonte && !strcmp(fonte, "embedded") ? "embedded" : "subtitle";
    int w = dur > 0 ? snprintf(d + k, n - k, ",\"ref\":{\"kind\":\"%s\",\"durationMs\":%ld,\"cues\":[", kind, dur)
                    : snprintf(d + k, n - k, ",\"ref\":{\"kind\":\"%s\",\"cues\":[", kind);
    if (w < 0 || (size_t)w >= n - k) return -1;
    k += (size_t)w;
    for (int i = 0; i < nf; i++) if (!pos_(d, n, &k, i ? ",[%ld,%ld]" : "[%ld,%ld]", f[i].ini, f[i].fim)) return -1;
    if (k + 3 >= n) return -1;
    d[k++] = ']'; d[k++] = '}'; d[k] = 0;
  }
  if (copia && copia[0]) {
    if (k + 20 >= n) return -1;
    k += (size_t)snprintf(d + k, n - k, ",\"copy\":{\"name\":");
    if (!txt_(d, n, &k, copia) || k + 3 >= n) return -1;
    d[k++] = '}'; d[k] = 0;
  }
  if (k + 2 >= n) return -1;
  d[k++] = '}'; d[k] = 0;
  return (int)k;
}
typedef struct { unsigned g; char url[700]; char *corpo; Pedido lista; } PedidoMarca;
static void *marcaFio(void *arg) {
  PedidoMarca *p = arg;
  char *resp = NULL;
  int st = enviar ? enviar(p->url, p->corpo, &resp) : 0, r = -1;
#ifndef NV_CLEANSTREAM_TESTE
  if (st < 200 || st >= 500) {   // no answer, or trouble at the server: once more, then it waits on the TV
    free(resp); resp = NULL;
    sleep(3);
    st = enviar(p->url, p->corpo, &resp);
  }
  if (st < 200 || st >= 500 || st == 429) {
    const char *cam = strstr(p->url, "/api/contribute/");
    if (cam && cleanmarcas_guardar(cam, p->corpo)) r = 3;
  }
  if (r == 3) {}
  else
#endif
  if (st >= 200 && st <= 299) {
    char status[24] = "pending";
    if (resp) js_texto(resp, NULL, "status", status, sizeof status);
    r = !strcmp(status, "approved") ? 2 : 1;
  } else if (st >= 400 && st <= 499) r = -2;   // o servidor recusou (longa demais, marcas demais...)
  free(resp);
  printf("[nuvioclean] mark shared: HTTP %d (%s)\n", st, r == 2 ? "applies for everyone" : r == 1 ? "waits for a check" : r == -2 ? "refused by the server" : r == 3 ? "kept on this TV, goes by itself later" : "failed"); fflush(stdout);
  int vale_ = 0;
  pthread_mutex_lock(&trava);
  if (p->g == geracao) { marcaResultado = r; vale_ = r == 1 || r == 2; }
  pthread_mutex_unlock(&trava);
  // A lista de novo, para a marca valer ja (mesma geracao: as falas e a legenda inglesa ficam)
  if (vale_ && p->lista.url[0]) {
    CleanItem *v = malloc(sizeof *v * CLEAN_MAX);
    if (v) { p->lista.g = p->g; tentar(&p->lista, v); free(v); }
  }
  free(p->corpo); free(p);
  return NULL;
}
void cleanstream_marcar(long ini, long fim, const char *cat, const char *sev, const char *canal, const char *com, const char *copia) {
  PedidoMarca *p = calloc(1, sizeof *p);
  if (!p) return;
  CleanFala *f = NULL; int nf = 0; char fonte[16] = ""; long dur = 0;
  pthread_mutex_lock(&trava);
  p->g = geracao;
  int ok = base[0] && tituloAtual[0], semTitulo = base[0] && !tituloAtual[0];
  if (ok) {
    char idc[128]; codificar(idc, sizeof idc, tituloAtual);
    size_t lb = strlen(base);
    snprintf(p->url, sizeof p->url, "%.*s/api/contribute/%s", (int)(lb && base[lb - 1] == '/' ? lb - 1 : lb), base, idc);
    snprintf(p->lista.url, sizeof p->lista.url, "%s", urlAtual); snprintf(p->lista.nome, sizeof p->lista.nome, "%s", nomeAtual);
    if (nLocal > 0 && (f = malloc(sizeof *f * (size_t)nLocal))) { memcpy(f, localFalas, sizeof *f * (size_t)nLocal); nf = nLocal; }
    snprintf(fonte, sizeof fonte, "%s", localFonte); dur = durLocal;
  }
  pthread_mutex_unlock(&trava);
  size_t cap = (size_t)nf * 26 + 2048;
  if (ok) p->corpo = malloc(cap);
  if (!ok || !p->corpo || clean_marca_json(p->corpo, cap, ini, fim, cat, sev, canal, com, f, nf, fonte, dur, copia) < 0) {
    printf("[nuvioclean] mark not sent: %s\n", ok ? "couldn't be written" : semTitulo ? "this title has no IMDb number" : "no server"); fflush(stdout);
    free(f); free(p->corpo); free(p);
    pthread_mutex_lock(&trava); marcaResultado = semTitulo ? -3 : -1; pthread_mutex_unlock(&trava);
    return;
  }
  free(f);
  pthread_t fio;
  if (pthread_create(&fio, NULL, marcaFio, p) == 0) pthread_detach(fio); else { free(p->corpo); free(p); }
}
int cleanstream_marca_resultado(void) {
  pthread_mutex_lock(&trava); int r = marcaResultado; marcaResultado = 0; pthread_mutex_unlock(&trava);
  return r;
}

// --- As cenas da IA desta TV como dicas para os editores (source "ai") ---
int clean_ia_dicas_json(char *d, size_t n, const CleanIaDica *v, int nv, const CleanFala *f, int nf,
                        const char *fonte, long dur) {
  size_t k = 0; int postas = 0;
  if (!d || n < 16) return -1;
  d[0] = 0;
  if (!f || nf < CLEAN_REF_MIN_FALAS) return 0;
  for (int i = 0; i < nv; i++) postas += v[i].fotos >= 2;
  if (!postas) return 0;
  k += (size_t)snprintf(d, n, "{\"hints\":[");
  postas = 0;
  for (int i = 0; i < nv; i++) {
    if (v[i].fotos < 2) continue;
    if (!pos_(d, n, &k, postas ? ",{\"startMs\":%ld,\"endMs\":%ld,\"kind\":" : "{\"startMs\":%ld,\"endMs\":%ld,\"kind\":", v[i].ini, v[i].fim)) return -1;
    if (!txt_(d, n, &k, v[i].tipo) || k + 80 >= n) return -1;
    k += (size_t)snprintf(d + k, n - k, ",\"notes\":[\"AI scene filter, score %.2f, %d pictures\"]}", (double)v[i].pico, v[i].fotos);
    if (k >= n) return -1;
    postas++;
  }
  if (k + 24 >= n) return -1;
  k += (size_t)snprintf(d + k, n - k, "],\"source\":\"ai\"");
  if (nf > CLEAN_REF_MAX_FALAS) nf = CLEAN_REF_MAX_FALAS;
  const char *kind = fonte && !strcmp(fonte, "embedded") ? "embedded" : "subtitle";
  int w = dur > 0 ? snprintf(d + k, n - k, ",\"ref\":{\"kind\":\"%s\",\"durationMs\":%ld,\"cues\":[", kind, dur)
                  : snprintf(d + k, n - k, ",\"ref\":{\"kind\":\"%s\",\"cues\":[", kind);
  if (w < 0 || (size_t)w >= n - k) return -1;
  k += (size_t)w;
  for (int i = 0; i < nf; i++) if (!pos_(d, n, &k, i ? ",[%ld,%ld]" : "[%ld,%ld]", f[i].ini, f[i].fim)) return -1;
  if (k + 4 >= n) return -1;
  d[k++] = ']'; d[k++] = '}'; d[k++] = '}'; d[k] = 0;
  return (int)k;
}
typedef struct { char url[700]; char *corpo; } PedidoDicas;
static void *dicasFio(void *arg) {
  PedidoDicas *p = arg;
  char *resp = NULL;
  int st = enviar ? enviar(p->url, p->corpo, &resp) : 0;
  free(resp);
  printf("[nuvioclean] AI scenes shared as hints: HTTP %d\n", st); fflush(stdout);
  free(p->corpo); free(p);
  return NULL;
}
void cleanstream_ia_dicas(const CleanIaDica *v, int nv) {
  PedidoDicas *p = calloc(1, sizeof *p);
  if (!p) return;
  CleanFala *f = NULL; int nf = 0; char fonte[16] = ""; long dur = 0;
  pthread_mutex_lock(&trava);
  int ok = base[0] && tituloAtual[0];
  if (ok) {
    char idc[128]; codificar(idc, sizeof idc, tituloAtual);
    size_t lb = strlen(base);
    snprintf(p->url, sizeof p->url, "%.*s/api/hints/%s", (int)(lb && base[lb - 1] == '/' ? lb - 1 : lb), base, idc);
    if (nLocal > 0 && (f = malloc(sizeof *f * (size_t)nLocal))) { memcpy(f, localFalas, sizeof *f * (size_t)nLocal); nf = nLocal; }
    snprintf(fonte, sizeof fonte, "%s", localFonte); dur = durLocal;
  }
  pthread_mutex_unlock(&trava);
  size_t cap = (size_t)nf * 26 + (size_t)nv * 160 + 1024;
  if (ok) p->corpo = malloc(cap);
  if (!ok || !p->corpo || clean_ia_dicas_json(p->corpo, cap, v, nv, f, nf, fonte, dur) <= 0) {
    free(f); free(p->corpo); free(p); return;
  }
  free(f);
  pthread_t fio;
  if (pthread_create(&fio, NULL, dicasFio, p) == 0) pthread_detach(fio); else { free(p->corpo); free(p); }
}

void cleanstream_pedir(const char *imdb, int t, int e) {
  Pedido *p = calloc(1, sizeof *p);
  if (!p) return;
  pthread_mutex_lock(&trava);
  p->g = ++geracao; nItens = 0;
  limparGeracaoLocked();
  // Revisao: o titulo anterior sai ja (um id que nao e tt... nao fazia pedido e deixava o anterior:
  // uma marca ia para o filme anterior e a lista dele voltava neste)
  tituloAtual[0] = urlAtual[0] = nomeAtual[0] = 0; marcaResultado = 0;
  int ok = cleanstream_montar_url(p->url, sizeof p->url, base, imdb, t, e);
  estado = !base[0] ? CLEAN_SEM_SERVIDOR : ok ? CLEAN_CARREGANDO : CLEAN_NADA;
  pthread_mutex_unlock(&trava);
  if (!ok) { free(p); return; }
  char id[64];
  if (t > 0 && e > 0) snprintf(id, sizeof id, "%s:%d:%d", imdb, t, e); else snprintf(id, sizeof id, "%s", imdb);
  pthread_mutex_lock(&trava); snprintf(tituloAtual, sizeof tituloAtual, "%s", id); pthread_mutex_unlock(&trava);
  nomeSalvo(p->nome, sizeof p->nome, id);
  pthread_mutex_lock(&trava); snprintf(urlAtual, sizeof urlAtual, "%s", p->url); snprintf(nomeAtual, sizeof nomeAtual, "%s", p->nome); marcaResultado = 0; pthread_mutex_unlock(&trava);
  pthread_t fio;
  if (pthread_create(&fio, NULL, trabalhar, p) == 0) pthread_detach(fio); else free(p);
}

void cleanstream_desligar(void) {
  pthread_mutex_lock(&trava);
  ++geracao; nItens = 0; estado = CLEAN_NADA;
  limparGeracaoLocked();
  tituloAtual[0] = urlAtual[0] = nomeAtual[0] = 0; marcaResultado = 0;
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
