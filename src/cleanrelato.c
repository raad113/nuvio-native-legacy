// Ver cleanrelato.h.
#include "cleanrelato.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cleanrelato_url(char *dst, size_t n, const char *base) {
  if (!base || !base[0]) return 0;
  size_t lb = strlen(base);
  int k = snprintf(dst, n, "%.*s/api/reports", (int)(base[lb - 1] == '/' ? lb - 1 : lb), base);
  return k > 0 && (size_t)k < n;
}

// Escapa para JSON em `out` (cabe: 6x). Devolve o fim.
static char *esc(char *out, const char *s) {
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { *out++ = '\\'; *out++ = (char)c; }
    else if (c == '\n') { *out++ = '\\'; *out++ = 'n'; }
    else if (c == '\r') { *out++ = '\\'; *out++ = 'r'; }
    else if (c == '\t') { *out++ = '\\'; *out++ = 't'; }
    else if (c < 0x20) out += sprintf(out, "\\u%04x", c);
    else *out++ = (char)c;
  }
  *out = 0;
  return out;
}

// As linhas de medicao de quadro (centenas por sessao) ficam de fora: os 20 000 caracteres sao
// para as linhas que explicam (addons, fileiras, alinhamento). Devolve copia (malloc) e conta.
static int medicao(const char *l) {
  static const char *const P[] = { "[quadro]", "[quadro-des]", "[swap]", "FPS=", "[tex-trace]", "[t] ", NULL };
  for (int i = 0; P[i]; i++) if (!strncmp(l, P[i], strlen(P[i]))) return 1;
  return 0;
}
// Linhas-chave: addons, fileiras da Home, colecoes, cartazes e o Nuvio Clean. A Home as escreve
// no comeco da sessao, que o fim guardado perderia; vao inteiras numa secao propria (as ultimas
// CLEANRELATO_CHAVE bytes delas).
#define CLEANRELATO_CHAVE 8000
// As linhas do Nuvio Clean (IA, pagina do ator, pulos, congelamento) tem uma parte so delas, as mais
// novas: o comeco da sessao e as linhas do catalogo/Trakt as empurravam para fora (log do dono, 19/12/2026)
#define CLEANRELATO_NC 3000
// O estado da IA de minuto em minuto ("[ia] state 3, ...: N pictures"): so o mais novo de cada sequencia
// interessa. Dez deles empurravam para fora por que a leitura a frente nao ligou (logs do dono, 26/12/2026).
static int iaPeriodica(const char *l) {
  const char *f = strchr(l, '\n'), *p = strstr(l, " pictures (");
  return !strncmp(l, "[ia] state ", 11) && p && (!f || p < f);
}
static int iaRepetida(const char *l) {
  if (!iaPeriodica(l)) return 0;
  const char *q = strstr(l, "\n[ia]");
  return q && iaPeriodica(q + 1);
}
static int linhaNc(const char *l) {
  static const char *const P[] = { "[nuvioclean]", "[ia]", "[pessoa]", "[congelou]", "[relato-3s]", "[video] 30 s", "[arranque] etapa", NULL };
  for (int i = 0; P[i]; i++) if (!strncmp(l, P[i], strlen(P[i]))) return 1;
  return 0;
}
// A sincronia da legenda tem a parte dela (dono, 25/12/2026: "a lot of time it is not syncing the
// subtitles"): as linhas da IA empurravam para fora justo as que dizem por que nao sincronizou.
#define CLEANRELATO_LEG 2600
static void juntaChave(char *buf, size_t *k, size_t cap, const char *l, size_t n, int rolar);
static int linhaLeg(const char *l) {
  static const char *const P[] = { "[legsync]", "[autosync]", "[legref]", "[audsync]", "[nuvioclean] no built-in", "[nuvioclean] built-in", "[nuvioclean] this copy's timing", "[legenda] escolha", "[legenda] automatica", "[legenda] faixa", "[legenda] change", "[legenda] download", "[legenda] SubRip", "[legenda] ASS/SSA", "[legenda] pre-download: descartado", "[legenda] texto", "[legendas]", "[trakt] connection", NULL };
  for (int i = 0; P[i]; i++) if (!strncmp(l, P[i], strlen(P[i]))) return 1;
  return 0;
}
static void linhasLeg(const char *t, char *dst, size_t cap) {
  size_t k = 0; dst[0] = 0;
  for (const char *l = t; *l; ) {
    const char *f = strchr(l, '\n'); size_t n = f ? (size_t)(f - l + 1) : strlen(l);
    if (linhaLeg(l)) juntaChave(dst, &k, cap, l, n, 1);
    l += n;
  }
}
static int chave(const char *l) {
  static const char *const P[] = { "[desc]", "[addons]", "[home]", "[fileiras]", "[col]", "[colecao]",
                                   "[colecoes]", "[colcapa]", "[congelou]", "[android]", "[avisos]", "[seguro]", "[tv]", "[poster]", "[descoberta]", "[nuvioclean]", "[ia]", "[pessoa]", "[queda]", "[legsync]", "[legenda]", "[autosync]", "[legref]", "[sync] aplicado", "[sync] estrutura", "[arabe]", "[perf] profile lock", "[fonte]", "[fontecache]", "[voltafonte]", "[fonteregra]", "[player]", NULL };
  for (int i = 0; P[i]; i++) if (!strncmp(l, P[i], strlen(P[i]))) return 1;
  return 0;
}
// As linhas-chave guardam o COMECO da sessao (addons, fileiras: ate metade) e o mais RECENTE
// (o filme e a fonte: a outra metade, as mais novas). So o fim, o filme enchia tudo e os
// addons saiam; so o comeco, o filme nao entrava.
static void juntaChave(char *buf, size_t *k, size_t cap, const char *l, size_t n, int rolar) {
  if (n >= cap - 1) return;
  if (!rolar && *k + n >= cap - 1) return;
  while (rolar && *k + n >= cap - 1) {
    char *nl = strchr(buf, '\n'); size_t tira = nl ? (size_t)(nl - buf + 1) : *k;
    memmove(buf, buf + tira, *k - tira + 1); *k -= tira;
  }
  memcpy(buf + *k, l, n); *k += n; buf[*k] = 0;
  if (buf[*k - 1] != '\n') { buf[(*k)++] = '\n'; buf[*k] = 0; }
}
static char *semMedicoes(const char *t, int *fora, char *chaves, size_t nch, char *nc, size_t knc) {
  size_t n = strlen(t), k1 = 0, k2 = 0, meio = nch / 2; char *o = malloc(n + 1), *w = o;
  char *fim = nch > 2 ? malloc(meio) : NULL;
  *fora = 0;
  size_t k3 = 0;
  if (nc && knc) nc[0] = 0;
  if (nch) chaves[0] = 0;
  if (fim) fim[0] = 0;
  if (!o) { free(fim); return NULL; }
  for (const char *l = t; *l; ) {
    const char *f = strchr(l, '\n'); size_t k = f ? (size_t)(f - l + 1) : strlen(l);
    if (medicao(l)) (*fora)++;
    else {
      memcpy(w, l, k); w += k;
      int rep = iaRepetida(l);
      if (nc && knc > 2 && !rep && linhaNc(l)) juntaChave(nc, &k3, knc, l, k, 1);
      if (!rep && chave(l) && fim) {
        if (k1 + k < meio - 1) juntaChave(chaves, &k1, meio, l, k, 0);
        else juntaChave(fim, &k2, meio, l, k, 1);
      }
    }
    l += k;
  }
  *w = 0;
  if (fim) {
    if (k2) { size_t u = strlen(chaves); snprintf(chaves + u, nch - u, "%s%s", k1 ? "...\n" : "", fim); }
    free(fim);
  }
  return o;
}

// Os quadros lentos e os passos do arranque (o dono, 19/12/2026: "pesado nos primeiros 10-20 s" e
// "mudar de fileira tem lag"). As linhas [quadro]/[t] sao medicoes e ficam fora do texto; aqui vao
// os LENTO_N piores quadros (com a linha [quadro-des]/[quadro-clr] de cada um), na ordem em que
// aconteceram, e os primeiros passos [t] da sessao.
#define CLEANRELATO_LENTO 6500
#define LENTO_N 16
#define GPU_N 8
static void lentos(const char *t, char *dst, size_t cap) {
  struct { double pior; const char *ini; size_t k; } top[LENTO_N]; int nt = 0;
  size_t k = 0, kt = 0; char passos[1600]; int np = 0;
  struct { const char *ini; size_t k; } gpu[GPU_N]; int ng = 0;
  passos[0] = 0; dst[0] = 0;
  for (const char *l = t; *l; ) {
    const char *f = strchr(l, '\n'); size_t n = f ? (size_t)(f - l + 1) : strlen(l);
    // A tela de descanso parada nao e o que a pessoa sente: fora dos piores quadros.
    const char *td = strstr(l, "tela=descanso");
    if (!strncmp(l, "[quadro] pior=", 14) && !(td && td < l + n)) {
      double v = atof(l + 14);
      // a linha e as que a explicam logo depois
      size_t tot = n; const char *q = l + n;
      while (*q && (!strncmp(q, "[quadro-des]", 12) || !strncmp(q, "[quadro-clr]", 12))) {
        const char *g = strchr(q, '\n'); size_t m = g ? (size_t)(g - q + 1) : strlen(q); tot += m; q += m;
      }
      int pos = -1;
      if (nt < LENTO_N) pos = nt++;
      else { int mi = 0; for (int i = 1; i < nt; i++) if (top[i].pior < top[mi].pior) mi = i; if (top[mi].pior < v) pos = mi; }
      if (pos >= 0) { top[pos].pior = v; top[pos].ini = l; top[pos].k = tot; }
    } else if (!strncmp(l, "[gpu-", 5) || !strncmp(l, "[4k]", 4)) {
      // ritmo da placa de video: as GPU_N ultimas linhas
      if (n < 400) { gpu[ng % GPU_N].ini = l; gpu[ng % GPU_N].k = n; ng++; }
    } else if (!strncmp(l, "[t] ", 4) && np < 40 && kt + n < sizeof passos - 1) {
      memcpy(passos + kt, l, n); kt += n; passos[kt] = 0; np++;
    }
    l += n;
  }
  // na ordem em que aconteceram
  for (int i = 1; i < nt; i++) for (int j = i; j > 0 && top[j].ini < top[j - 1].ini; j--) { __typeof__(top[0]) x = top[j]; top[j] = top[j - 1]; top[j - 1] = x; }
  if (nt) k += (size_t)snprintf(dst + k, cap - k, "Slow frames (worst %d, in order):\n", nt);
  for (int i = 0; i < nt && k + 2 < cap; i++) {
    size_t m = top[i].k; if (m > 1200) m = 1200;
    if (k + m + 2 >= cap) break;
    memcpy(dst + k, top[i].ini, m); k += m;
    if (dst[k - 1] != '\n') dst[k++] = '\n';
    dst[k] = 0;
  }
  for (int i = ng > GPU_N ? ng - GPU_N : 0, um = 1; i < ng; i++, um = 0) {
    size_t m = gpu[i % GPU_N].k;
    if (k + m + 40 >= cap) break;
    if (um) k += (size_t)snprintf(dst + k, cap - k, "Graphics chip:\n");
    memcpy(dst + k, gpu[i % GPU_N].ini, m); k += m;
    if (dst[k - 1] != '\n') dst[k++] = '\n';
    dst[k] = 0;
  }
  if (np && k + kt + 40 < cap) k += (size_t)snprintf(dst + k, cap - k, "Start-up steps:\n%s", passos);
  if (k) snprintf(dst + k, cap - k, "---\n");
}

// O fim do log que sempre cabe depois do resumo.
#define CLEANRELATO_FIM 2500
// Tira linhas do MEIO ate caber em `max` bytes: ficam o comeco da sessao e o mais recente.
static void encurtar(char *t, size_t max) {
  size_t n = strlen(t), a, b;
  if (n <= max) return;
  if (max < 200) { t[0] = 0; return; }
  max -= 8;
  a = max / 2; while (a && t[a - 1] != '\n') a--;
  b = n - (max - a); while (b < n && t[b - 1] != '\n') b++;
  memmove(t + a + 4, t + b, n - b + 1); memcpy(t + a, "...\n", 4);
}

char *cleanrelato_corpo(const char *kind, const char *versao, const char *plataforma,
                        const char *cabeca, const char *texto) {
  const char *k = kind && (!strcmp(kind, "crash") || !strcmp(kind, "sync") || !strcmp(kind, "log")) ? kind : "error";
  char cab[4300 + CLEANRELATO_CHAVE + CLEANRELATO_NC + CLEANRELATO_LENTO + CLEANRELATO_LEG + 160], nota[96] = "";
  char *chaves = malloc(CLEANRELATO_CHAVE);
  char nc[CLEANRELATO_NC];
  if (!chaves) return NULL;
  int kc = snprintf(cab, sizeof cab, "Nuvio Clean Legacy %s (%s)\n", versao ? versao : "?", plataforma ? plataforma : "?");
  if (cabeca && cabeca[0] && kc > 0)
    snprintf(cab + kc, sizeof cab - (size_t)kc, "%.4000s%s---\n", cabeca, cabeca[strlen(cabeca) - 1] == '\n' ? "" : "\n");
  if (!texto) texto = "";
  int fora = 0;
  const char *original = texto;   // com as medicoes: os quadros lentos saem dele
  char *limpo = semMedicoes(texto, &fora, chaves, CLEANRELATO_CHAVE, nc, sizeof nc);
  if (limpo) texto = limpo;
  if (fora && kc > 0) { size_t u = strlen(cab); snprintf(cab + u, sizeof cab - u, "(%d measurement lines left out)\n", fora); }
  { char *lt = malloc(CLEANRELATO_LENTO);
    if (lt) { lentos(original, lt, CLEANRELATO_LENTO); }
    if (lt && lt[0]) { size_t u = strlen(cab); snprintf(cab + u, sizeof cab - u, "%s", lt); }
    free(lt); }
  if (chaves[0] && strlen(texto) > CLEANRELATO_MAX_TEXTO - strlen(cab) - 64) {
    char leg[CLEANRELATO_LEG]; linhasLeg(texto, leg, sizeof leg);
    size_t u = strlen(cab);
    // O RESUMO TAMBEM TEM TETO (30/12/2026: depois de um filme ele passava do limite sozinho, a conta do que
    // cabe dava a volta no size_t e ia o log inteiro, 190 KB: HTTP 413). As linhas-chave cedem, pelo meio.
    size_t outros = u + strlen(nc) + strlen(leg) + CLEANRELATO_FIM + 260;
    encurtar(chaves, outros < CLEANRELATO_MAX_TEXTO ? CLEANRELATO_MAX_TEXTO - outros : 0);
    snprintf(cab + u, sizeof cab - u, "Key lines (add-ons, rows, collections):\n%s---\n", chaves);
    if (nc[0]) { u = strlen(cab); snprintf(cab + u, sizeof cab - u, "Nuvio Clean lines (AI, cast page, skips):\n%s---\n", nc); }
    if (leg[0]) { u = strlen(cab); snprintf(cab + u, sizeof cab - u, "Subtitle sync lines:\n%s---\n", leg); }
  }
  if (strlen(cab) > CLEANRELATO_MAX_TEXTO - 1064) {   // nunca deveria: uma cabeca enorme
    size_t c = CLEANRELATO_MAX_TEXTO - 1064;
    while (c && cab[c - 1] != '\n') c--;
    cab[c] = 0;
  }
  size_t n = strlen(texto), cabe = CLEANRELATO_MAX_TEXTO - strlen(cab) - 64;
  const char *ini = texto;
  if (n > cabe) {
    ini = texto + (n - cabe);
    while (*ini && ((unsigned char)*ini & 0xC0) == 0x80) ini++;   // nunca no meio de um caractere
    const char *nl = strchr(ini, '\n');                          // comeca numa linha inteira
    if (nl && nl - ini < 400) ini = nl + 1;
    snprintf(nota, sizeof nota, "(start of the log cut: last %zu of %zu bytes)\n", strlen(ini), n);
  }
  size_t total = strlen(cab) + strlen(nota) + strlen(ini);
  char *j = malloc(total * 6 + 64);
  if (!j) { free(limpo); free(chaves); return NULL; }
  char *p = j + sprintf(j, "{\"kind\":\"%s\",\"text\":\"", k);
  p = esc(p, cab); p = esc(p, nota); p = esc(p, ini);
  strcpy(p, "\"}");
  free(limpo); free(chaves);
  return j;
}

// --- anotacoes no topo do relato ---
#include <pthread.h>
static pthread_mutex_t travaNotas = PTHREAD_MUTEX_INITIALIZER;
static char notas[1500];
void cleanrelato_anotar(const char *linha) {
  if (!linha || !linha[0]) return;
  pthread_mutex_lock(&travaNotas);
  size_t n = strlen(notas), l = strlen(linha) + 1;
  if (l >= sizeof notas) l = sizeof notas - 1;
  if (n + l >= sizeof notas) {   // tira as mais velhas, linha por linha
    size_t corte = n + l - (sizeof notas - 1);
    const char *p = notas + corte;
    while (*p && p[-1] != '\n') p++;
    memmove(notas, p, strlen(p) + 1); n = strlen(notas);
  }
  snprintf(notas + n, sizeof notas - n, "%.*s\n", (int)(l - 1), linha);
  pthread_mutex_unlock(&travaNotas);
}
int cleanrelato_anotacoes(char *dst, size_t n) {
  pthread_mutex_lock(&travaNotas);
  int k = snprintf(dst, n, "%s", notas);
  pthread_mutex_unlock(&travaNotas);
  return k < 0 ? 0 : k >= (int)n ? (int)n - 1 : k;
}
