// Nuvio Clean Legacy: as regras de pular e silenciar. Ver cleanregras.h.
#include "cleanregras.h"
#include "js.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Valor true/false de "chave" em [ini,fim); `padrao` quando ausente.
static int logico(const char *ini, const char *fim, const char *chave, int padrao) {
  char busca[40]; size_t k = strlen(chave);
  if (k + 3 > sizeof busca) return padrao;
  busca[0] = '"'; memcpy(busca + 1, chave, k); busca[k + 1] = '"'; busca[k + 2] = 0;
  for (const char *p = ini; p && p < fim; p++) {
    p = strstr(p, busca);
    if (!p || p >= fim) break;
    const char *q = p + k + 2;
    while (q < fim && (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r')) q++;
    if (q >= fim || *q != ':') continue;
    q++;
    while (q < fim && (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r')) q++;
    if (fim - q >= 4 && !strncmp(q, "true", 4)) return 1;
    if (fim - q >= 5 && !strncmp(q, "false", 5)) return 0;
    return padrao;
  }
  return padrao;
}

static int lerLista(const char *j, const char *chave, int confirmada, CleanItem *out, int n, int max) {
  for (const char *p = js_array(j, NULL, chave); p && n < max; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    if (!f || *p != '{') continue;
    double a = js_num(p, f, "startMs", -1), b = js_num(p, f, "endMs", -1);
    if (a < 0 || b <= a) continue;
    CleanItem c; memset(&c, 0, sizeof c);
    char canal[16] = "both";
    js_texto(p, f, "channel", canal, sizeof canal);
    js_texto(p, f, "category", c.categoria, sizeof c.categoria);
    js_texto(p, f, "severity", c.severidade, sizeof c.severidade);
    c.ini_ms = (long)a; c.fim_ms = (long)b;
    c.audio = !strcmp(canal, "audio");
    c.confirmada = confirmada;
    c.disputada = logico(p, f, "disputed", 0);
    c.criancas = logico(p, f, "forChildren", 1);
    c.dur_ms = (long)js_num(p, f, "durationMs", 0);
    char ref[24] = "";
    js_texto(p, f, "refId", ref, sizeof ref);
    if (clean_ref_id_valido(ref)) memcpy(c.ref_id, ref, 17);
    c.srv_ini = c.ini_ms; c.srv_fim = c.fim_ms;
    out[n++] = c;
  }
  return n;
}

int clean_ref_id_valido(const char *s) {
  if (!s) return 0;
  for (int i = 0; i < 16; i++) if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return 0;
  return s[16] == 0;
}

static int porInicio(const void *a, const void *b) {
  long x = ((const CleanItem *)a)->ini_ms, y = ((const CleanItem *)b)->ini_ms;
  return x < y ? -1 : x > y;
}

int clean_extrair(const char *json, CleanItem *out, int max) {
  if (!json) return -1;
  while (*json == ' ' || *json == '\n' || *json == '\r' || *json == '\t') json++;
  if (*json != '{') return -1;
  int n = lerLista(json, "skips", 1, out, 0, max);
  n = lerLista(json, "pending", 0, out, n, max);
  qsort(out, (size_t)n, sizeof *out, porInicio);
  return n;
}

double clean_escala(double dur_copia_s, double dur_marcada_s) {
  static const double RAZOES[] = { 23.976 / 25.0, 25.0 / 23.976, 24.0 / 25.0, 25.0 / 24.0 };
  if (dur_copia_s <= 0 || dur_marcada_s <= 0) return 1.0;
  double r = dur_copia_s / dur_marcada_s;
  for (unsigned i = 0; i < sizeof RAZOES / sizeof *RAZOES; i++)
    if (fabs(r - RAZOES[i]) / RAZOES[i] < 0.003) return RAZOES[i];
  return 1.0;
}

static long em(long ms, double escala) { return escala == 1.0 ? ms : lround((double)ms * escala); }

static int iaPula(const CleanItem *c) { return !strcmp(c->categoria, "kissing") || !strcmp(c->categoria, "sex"); }
static int conta(const CleanItem *c, int infantil) {
  if (c->audio) return 0;
  // IA de outras TVs: so o perfil infantil pula, e so beijo e sexo (a nudez e coberta)
  // ia 2 = a IA desta TV pela tela: nada e pulado (so coberto), nem no perfil infantil
  if (c->ia) return c->ia == 1 && infantil && iaPula(c);
  return infantil ? (c->confirmada || c->criancas) : !c->disputada;
}

int clean_cena_ativa(const CleanItem *v, int n, long pos_ms, double escala, int infantil,
                     long dur_ms, long *destino_ms) {
  int achou = -1;
  for (int i = 0; i < n; i++) {
    if (!conta(&v[i], infantil)) continue;
    long a = em(v[i].ini_ms, escala) - CLEAN_MARGEM_MS;
    long b = em(v[i].fim_ms, escala) + CLEAN_MARGEM_MS - CLEAN_MARGEM_FIM_MS;
    if (pos_ms >= a && pos_ms < b) { achou = i; break; }
  }
  if (achou < 0) return -1;
  long destino = em(v[achou].fim_ms, escala) + CLEAN_MARGEM_MS + CLEAN_POUSO_MS;
  // Cenas que se encostam no ponto de pouso: o pulo passa por todas
  for (int mudou = 1; mudou;) {
    mudou = 0;
    for (int i = 0; i < n; i++) {
      if (!conta(&v[i], infantil)) continue;
      long a = em(v[i].ini_ms, escala) - CLEAN_MARGEM_MS;
      long fim = em(v[i].fim_ms, escala) + CLEAN_MARGEM_MS + CLEAN_POUSO_MS;
      if (a <= destino && fim > destino) { destino = fim; mudou = 1; }
    }
  }
  if (dur_ms > 0 && destino > dur_ms - 1000) destino = dur_ms - 1000;
  // Perto do fim o destino preso pode cair antes de onde o video ja esta: nao pular para tras
  if (destino <= pos_ms) return -1;
  if (destino_ms) *destino_ms = destino;
  return achou;
}

int clean_ia_extrair(const char *json, CleanItem *out, int max) {
  int n = 0;
  if (!json || !out) return 0;
  for (const char *p = js_array(json, NULL, "aiScenes"); p && n < max; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    if (!f || *p != '{') continue;
    double a = js_num(p, f, "startMs", -1), b = js_num(p, f, "endMs", -1);
    char ref[24] = "", kind[16] = "";
    js_texto(p, f, "refId", ref, sizeof ref); js_texto(p, f, "kind", kind, sizeof kind);
    if (a < 0 || b <= a || !clean_ref_id_valido(ref)) continue;
    if (strcmp(kind, "kissing") && strcmp(kind, "nudity") && strcmp(kind, "sex")) continue;
    CleanItem c; memset(&c, 0, sizeof c);
    c.ini_ms = c.srv_ini = (long)a; c.fim_ms = c.srv_fim = (long)b; c.ia = 1; c.criancas = 1;
    memcpy(c.ref_id, ref, 17); snprintf(c.categoria, sizeof c.categoria, "%s", kind);
    out[n++] = c;
  }
  qsort(out, (size_t)n, sizeof *out, porInicio);
  return n;
}

int clean_coberta(const CleanItem *v, int n, long pos_ms, int infantil, const unsigned char *dispensada, long *fim_ms) {
  long d;
  if (clean_cena_ativa(v, n, pos_ms, 1.0, infantil, 0, &d) >= 0) return -1;   // o pulo/cartao ganha
  for (int i = 0; i < n; i++) {
    if (!v[i].ia || (dispensada && dispensada[i])) continue;
    if (infantil && v[i].ia == 1 && strcmp(v[i].categoria, "nudity")) continue;   // beijo/sexo de outras TVs: pulados
    long a = v[i].ini_ms - CLEAN_MARGEM_MS, b = v[i].fim_ms + CLEAN_MARGEM_MS - CLEAN_MARGEM_FIM_MS;
    if (pos_ms >= a && pos_ms < b) { if (fim_ms) *fim_ms = b; return i; }
  }
  return -1;
}

int clean_mudo_ativo(const CleanItem *v, int n, long pos_ms, double escala) {
  for (int i = 0; i < n; i++) {
    if (!v[i].audio) continue;
    long a = em(v[i].ini_ms, escala) - CLEAN_MARGEM_MS;
    long b = em(v[i].fim_ms, escala) + CLEAN_MARGEM_MS - CLEAN_MARGEM_FIM_MS;
    if (pos_ms >= a && pos_ms < b) return 1;
  }
  return 0;
}

int clean_ia_marca(const char *tipo, const char **categoria, const char **severidade) {
  const char *c = NULL, *v = NULL;
  if (!tipo) return 0;
  if (!strcmp(tipo, "kissing")) { c = "sex"; v = "low"; }
  else if (!strcmp(tipo, "nudity")) { c = "nudity"; v = "medium"; }
  else if (!strcmp(tipo, "sex")) { c = "sex"; v = "high"; }
  else return 0;
  if (categoria) *categoria = c;
  if (severidade) *severidade = v;
  return 1;
}
