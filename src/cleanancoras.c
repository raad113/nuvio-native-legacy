// Ver cleanancoras.h. Segue CleanStreamAnchors.kt passo a passo (mesmas constantes).
#include "cleanancoras.h"
#include "js.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define JANELA1_MS (15L * 60000L)
#define JANELA2_MS (40L * 60000L)
#define MIN_CONCORDAM 4
#define MIN_PARTE 0.5
#define VANTAGEM 1.5
#define MESMO_DESLOC_MS 3000L
#define FOLGA_LINHA_MS 400L
#define MAX_DESLOC_MS (25L * 60000L)
#define RETA_MIN_PONTOS 6
#define RETA_MIN_SPAN_MS (5L * 60000L)
#define RETA_MAX_VELOC 0.003
#define RETA_VOLTAS 3
#define GLOBAL_LOCAL 0.6
#define GLOBAL_INICIOS 4
#define GLOBAL_MIN_PARTE 0.6
static const double ESCALAS[5] = { 1.0, 23.976 / 25.0, 25.0 / 23.976, 24.0 / 25.0, 25.0 / 24.0 };

typedef struct { int ancora; long t, ini, fim; } Par;
struct CleanAncMatch { Par *p; int n, nAnc; int globalFeito, temGlobal; CleanTransf global; };
typedef struct { double escala; long desloc; int ancoras, ordem; } Cand;

// ------------------------------------------------------------------ palavras

#define MAX_PAL 48
#define TAM_PAL 40
typedef struct { int n; char w[MAX_PAL][TAM_PAL]; } Palavras;

static int ehParte(uint32_t c) { return c == '*' || (c >= '0' && c <= '9') || clean_pal_letra(c); }

// Minusculas, sem <tags> e {tags}, sem apostrofo; corta no que nao e letra, digito ou '*'.
static void palavras(const char *s, Palavras *out) {
  char limpo[1024]; size_t k = 0; int dentro = 0;
  out->n = 0;
  for (; *s && k + 1 < sizeof limpo; s++) {
    char c = *s;
    if (!dentro && (c == '<' || c == '{')) { dentro = c == '<' ? '>' : '}'; limpo[k++] = ' '; continue; }
    if (dentro) { if (c == dentro) dentro = 0; continue; }
    if (c == '\'') continue;
    limpo[k++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
  }
  limpo[k] = 0;
  const char *p = limpo;
  char atual[TAM_PAL]; size_t la = 0;
  for (;;) {
    uint32_t cp = 0; int b = clean_pal_utf8(p, &cp);
    if (b && ehParte(cp)) {
      if (la + (size_t)b < TAM_PAL) { memcpy(atual + la, p, (size_t)b); la += (size_t)b; }
      p += b; continue;
    }
    if (la && out->n < MAX_PAL) { atual[la] = 0; memcpy(out->w[out->n++], atual, la + 1); }
    la = 0;
    if (!b) break;
    p += b;
  }
}

static const char *const PREFIXOS[] = { "god", "mother", "motha", "bull", "horse", "chicken", "dip", "holy", "ape", "dumb", NULL };
static const char *const SUFIXOS[] = { "s", "es", "ed", "er", "ers", "ing", "in", "y", "ty", "tiest", "ting", "head", "heads",
  "hole", "holes", "face", "it", "ass", "bag", NULL };

// O miolo `pat` (com '*' = uma letra qualquer) e exatamente w[0..n).
static int casaMiolo(const char *pat, const char *w, size_t n) {
  const char *fim = w + n;
  while (*pat) {
    if (w >= fim) return 0;
    if (*pat == '*') {
      uint32_t c; int b = clean_pal_utf8(w, &c);
      if (!b || w + b > fim || !clean_pal_letra(c)) return 0;
      w += b; pat++;
    } else { if (*pat != *w) return 0; pat++; w++; }
  }
  return w == fim;
}
static int casaPalavra(const char *pat, const char *w, int sozinha) {
  size_t n = strlen(w);
  if (!sozinha) return casaMiolo(pat, w, n);
  for (int i = -1; i < 0 || PREFIXOS[i]; i++) {
    size_t lp = i < 0 ? 0 : strlen(PREFIXOS[i]);
    if (lp && (lp > n || strncmp(w, PREFIXOS[i], lp))) continue;
    for (int j = -1; j < 0 || SUFIXOS[j]; j++) {
      size_t ls = j < 0 ? 0 : strlen(SUFIXOS[j]);
      if (lp + ls > n || (ls && strcmp(w + n - ls, SUFIXOS[j]))) continue;
      if (casaMiolo(pat, w + lp, n - lp - ls)) return 1;
    }
  }
  return 0;
}

// O padrao de uma ancora: suas palavras com letra, sem o que esta entre parenteses; NULL (0)
// quando tem menos de 4 letras.
static int padrao(const char *texto, Palavras *pad) {
  char sem[256]; size_t k = 0; int par = 0;
  for (; *texto && k + 1 < sizeof sem; texto++) {
    if (*texto == '(') { par = 1; sem[k++] = ' '; continue; }
    if (par) { if (*texto == ')') par = 0; continue; }
    sem[k++] = *texto;
  }
  sem[k] = 0;
  Palavras todas; palavras(sem, &todas);
  int letras = 0; pad->n = 0;
  for (int i = 0; i < todas.n; i++) {
    const char *p = todas.w[i]; int tem = 0;
    for (;;) { uint32_t c; int b = clean_pal_utf8(p, &c); if (!b) break; if (clean_pal_letra(c)) { tem = 1; letras++; } p += b; }
    if (tem) memcpy(pad->w[pad->n++], todas.w[i], TAM_PAL);
  }
  return pad->n > 0 && letras >= 4;
}

static int contemSequencia(const Palavras *w, const Palavras *pad) {
  if (pad->n > w->n) return 0;
  for (int s = 0; s + pad->n <= w->n; s++) {
    int ok = 1;
    for (int i = 0; i < pad->n && ok; i++) ok = casaPalavra(pad->w[i], w->w[s + i], pad->n == 1);
    if (ok) return 1;
  }
  return 0;
}

// ------------------------------------------------------------------ JSON

int clean_ancoras_extrair(const char *json, CleanAncora *out, int max) {
  int n = 0;
  if (!json || !out || max <= 0) return 0;
  const char *e = js_array(json, NULL, "anchors");
  for (; e && n < max; e = js_prox(js_fim(e))) {
    if (*e != '{') break;
    const char *f = js_fim(e);
    if (!f) break;
    CleanAncora a; a.texto[0] = 0;
    double t = js_num(e, f + 1, "t", -1);
    if (t < 0 || !js_texto(e, f + 1, "text", a.texto, sizeof a.texto) || !a.texto[0]) continue;
    a.t_ms = (long)t;
    out[n++] = a;
  }
  return n;
}

// ------------------------------------------------------------------ casar

static int porInicio(const void *a, const void *b) {
  long x = ((const CleanFrase *)a)->ini, y = ((const CleanFrase *)b)->ini;
  return x < y ? -1 : x > y;
}

CleanAncMatch *clean_ancoras_casar(const CleanAncora *a, int na, const CleanFrase *v, int n) {
  CleanAncMatch *m = calloc(1, sizeof *m);
  if (!m) return NULL;
  if (!a || na <= 0 || !v || n <= 0) return m;
  CleanFrase *ord = malloc(sizeof *ord * (size_t)n);
  Palavras *pw = malloc(sizeof *pw * (size_t)n);
  int cap = 64;
  m->p = malloc(sizeof *m->p * (size_t)cap);
  if (!ord || !pw || !m->p) { free(ord); free(pw); free(m->p); m->p = NULL; return m; }
  memcpy(ord, v, sizeof *ord * (size_t)n);
  qsort(ord, (size_t)n, sizeof *ord, porInicio);
  for (int i = 0; i < n; i++) palavras(ord[i].texto ? ord[i].texto : "", &pw[i]);
  char *usada = calloc((size_t)na, 1);
  for (int i = 0; i < na; i++) {
    Palavras pad;
    if (!padrao(a[i].texto, &pad)) continue;
    int lo = 0, hi = n;   // primeira linha com ini >= t - 25 min
    while (lo < hi) { int mid = (lo + hi) / 2; if (ord[mid].ini < a[i].t_ms - MAX_DESLOC_MS) lo = mid + 1; else hi = mid; }
    for (int c = lo; c < n && ord[c].ini <= a[i].t_ms + MAX_DESLOC_MS; c++) {
      if (!contemSequencia(&pw[c], &pad)) continue;
      if (m->n == cap) { Par *np = realloc(m->p, sizeof *np * (size_t)(cap *= 2)); if (!np) break; m->p = np; }
      m->p[m->n++] = (Par){ i, a[i].t_ms, ord[c].ini, ord[c].fim };
      if (usada && !usada[i]) { usada[i] = 1; m->nAnc++; }
    }
  }
  free(usada); free(ord); free(pw);
  return m;
}

int clean_ancoras_pares(const CleanAncMatch *m) { return m ? m->n : 0; }
void clean_ancoras_liberar(CleanAncMatch *m) { if (m) { free(m->p); free(m); } }

// ------------------------------------------------------------------ medir

static int concorda(const Par *p, double escala, double desloc) {
  double at = escala * (double)p->t + desloc;
  return at >= (double)(p->ini - FOLGA_LINHA_MS) && at <= (double)(p->fim + FOLGA_LINHA_MS);
}

// Ancoras distintas entre os pares `idx` (ou todos com idx NULL) que aceitam (escala, desloc).
static int ancorasDistintas(const Par *p, const int *idx, int n, int soConcordam, double escala, double desloc, char *marca, int nMarca) {
  int c = 0;
  memset(marca, 0, (size_t)nMarca);
  for (int k = 0; k < n; k++) {
    const Par *q = &p[idx ? idx[k] : k];
    if (soConcordam && !concorda(q, escala, desloc)) continue;
    if (q->ancora < nMarca && !marca[q->ancora]) { marca[q->ancora] = 1; c++; }
  }
  return c;
}

typedef struct { long pos; int d, ancora; } Ev;
static int porEv(const void *a, const void *b) {
  const Ev *x = a, *y = b;
  if (x->pos != y->pos) return x->pos < y->pos ? -1 : 1;
  return y->d - x->d;   // abre antes de fechar
}
typedef struct { long de, ate; int n; } Trecho;

// Para uma escala: o deslocamento que mais ancoras aceitam e o melhor bem separado dele (ate 2).
static int varrer(const Par *p, const int *idx, int n, double escala, int nMarca, Cand out[2]) {
  Ev *ev = malloc(sizeof *ev * (size_t)(2 * n + 1));
  Trecho *tr = malloc(sizeof *tr * (size_t)(2 * n + 1));
  int *aberto = calloc((size_t)nMarca + 1, sizeof *aberto);
  int ne = 0, nt = 0, abertos = 0, r = 0;
  if (!ev || !tr || !aberto) goto fim;
  for (int k = 0; k < n; k++) {
    const Par *q = &p[idx ? idx[k] : k];
    long esc = lround((double)q->t * escala);
    ev[ne++] = (Ev){ q->ini - FOLGA_LINHA_MS - esc, +1, q->ancora };
    ev[ne++] = (Ev){ q->fim + FOLGA_LINHA_MS - esc, -1, q->ancora };
  }
  qsort(ev, (size_t)ne, sizeof *ev, porEv);
  for (int i = 0; i < ne; i++) {
    int an = ev[i].ancora;
    if (ev[i].d > 0) { if (aberto[an]++ == 0) abertos++; }
    else if (aberto[an] > 0) { if (--aberto[an] == 0) abertos--; }
    if (i + 1 < ne && ev[i + 1].pos > ev[i].pos && abertos > 0) tr[nt++] = (Trecho){ ev[i].pos, ev[i + 1].pos, abertos };
  }
  if (!nt) goto fim;
  int top = 0;
  for (int i = 1; i < nt; i++) if (tr[i].n > tr[top].n) top = i;
  long de = tr[top].de, ate = tr[top].ate;
  for (int i = 0; i < nt; i++)
    if (tr[i].n == tr[top].n && tr[i].ate >= tr[top].de - MESMO_DESLOC_MS && tr[i].de <= tr[top].ate + MESMO_DESLOC_MS) {
      if (tr[i].de < de) de = tr[i].de;
      if (tr[i].ate > ate) ate = tr[i].ate;
    }
  long desloc = (de + ate) / 2;
  out[r++] = (Cand){ escala, desloc, tr[top].n, 0 };
  int seg = -1;
  for (int i = 0; i < nt; i++)
    if ((tr[i].ate < desloc - MESMO_DESLOC_MS || tr[i].de > desloc + MESMO_DESLOC_MS) && (seg < 0 || tr[i].n > tr[seg].n)) seg = i;
  if (seg >= 0) out[r++] = (Cand){ escala, (tr[seg].de + tr[seg].ate) / 2, tr[seg].n, 0 };
fim:
  free(ev); free(tr); free(aberto);
  return r;
}

// Reta pelos meios das linhas que concordam (uma por ancora), ate 3 voltas; 0 quando nao serve.
static int refinar(const Par *p, const int *idx, int n, Cand venc, int nMarca, CleanTransf *out) {
  double escala = venc.escala, desloc = (double)venc.desloc;
  int tem = 0;
  int *melhor = malloc(sizeof *melhor * (size_t)(nMarca + 1));
  if (!melhor) return 0;
  for (int volta = 0; volta < RETA_VOLTAS; volta++) {
    for (int a = 0; a < nMarca; a++) melhor[a] = -1;
    for (int k = 0; k < n; k++) {
      int ik = idx ? idx[k] : k; const Par *q = &p[ik];
      if (!concorda(q, escala, desloc)) continue;
      double prev = (double)q->t * escala + desloc;
      if (melhor[q->ancora] < 0) { melhor[q->ancora] = ik; continue; }
      const Par *b = &p[melhor[q->ancora]];
      if (fabs((double)((q->ini + q->fim) / 2) - prev) < fabs((double)((b->ini + b->fim) / 2) - prev)) melhor[q->ancora] = ik;
    }
    int np = 0; double mx = 0, my = 0;
    for (int a = 0; a < nMarca; a++) if (melhor[a] >= 0) { const Par *q = &p[melhor[a]]; mx += (double)q->t; my += (q->ini + q->fim) / 2.0; np++; }
    if (np < RETA_MIN_PONTOS) break;
    mx /= np; my /= np;
    double sxx = 0, sxy = 0;
    for (int a = 0; a < nMarca; a++) if (melhor[a] >= 0) {
      const Par *q = &p[melhor[a]]; double dx = (double)q->t - mx;
      sxx += dx * dx; sxy += dx * ((q->ini + q->fim) / 2.0 - my);
    }
    if (sxx < (double)RETA_MIN_SPAN_MS * (double)RETA_MIN_SPAN_MS / 4.0) break;
    double incl = sxy / sxx;
    if (fabs(incl / venc.escala - 1.0) > RETA_MAX_VELOC) break;
    escala = incl; desloc = my - incl * mx;
    *out = (CleanTransf){ escala, lround(desloc) }; tem = 1;
  }
  free(melhor);
  return tem;
}

// Estavel, como sortedByDescending: empate fica na ordem em que veio.
static int porAncorasDesc(const void *a, const void *b) {
  const Cand *x = a, *y = b;
  return x->ancoras != y->ancoras ? y->ancoras - x->ancoras : x->ordem - y->ordem;
}

static int ajusteFilme(CleanAncMatch *m, CleanTransf *out) {
  if (m->globalFeito) { if (m->temGlobal) *out = m->global; return m->temGlobal; }
  m->globalFeito = 1;
  int nMarca = 0;
  for (int k = 0; k < m->n; k++) if (m->p[k].ancora + 1 > nMarca) nMarca = m->p[k].ancora + 1;
  char *marca = malloc((size_t)nMarca + 1);
  if (!marca) return 0;
  int nAnc = ancorasDistintas(m->p, NULL, m->n, 0, 0, 0, marca, nMarca);
  if (nAnc >= MIN_CONCORDAM * 2) {
    Cand c[10]; int nc = 0;
    for (int s = 0; s < 5; s++) nc += varrer(m->p, NULL, m->n, ESCALAS[s], nMarca, c + nc);
    for (int i = 0; i < nc; i++) c[i].ordem = i;
    qsort(c, (size_t)nc, sizeof *c, porAncorasDesc);
    int melhorConc = -1; CleanTransf melhor = { 1.0, 0 };
    for (int i = 0; i < nc && i < GLOBAL_INICIOS; i++) {
      CleanTransf t;
      if (!refinar(m->p, NULL, m->n, c[i], nMarca, &t)) continue;
      int conc = ancorasDistintas(m->p, NULL, m->n, 1, t.escala, (double)t.desloc_ms, marca, nMarca);
      if (conc > melhorConc) { melhorConc = conc; melhor = t; }
    }
    int precisa = (int)(nAnc * GLOBAL_MIN_PARTE);
    if (precisa < MIN_CONCORDAM * 2) precisa = MIN_CONCORDAM * 2;
    if (melhorConc >= precisa) { m->global = melhor; m->temGlobal = 1; }
  }
  free(marca);
  if (m->temGlobal) *out = m->global;
  return m->temGlobal;
}

static int melhorDesloc(const Par *p, const int *idx, int n, long t, int nMarca, char *marca, CleanTransf *out) {
  int nAnc = ancorasDistintas(p, idx, n, 0, 0, 0, marca, nMarca);
  if (nAnc < MIN_CONCORDAM) return 0;
  Cand c[10]; int nc = 0;
  for (int s = 0; s < 5; s++) nc += varrer(p, idx, n, ESCALAS[s], nMarca, c + nc);
  if (!nc) return 0;
  int v = 0;
  for (int i = 1; i < nc; i++) if (c[i].ancoras > c[v].ancoras) v = i;
  int precisa = (int)(nAnc * MIN_PARTE);
  if (precisa < MIN_CONCORDAM) precisa = MIN_CONCORDAM;
  if (c[v].ancoras < precisa) return 0;
  double vAt = c[v].escala * (double)t + (double)c[v].desloc;
  int seg = 0;
  for (int i = 0; i < nc; i++)
    if (fabs(c[i].escala * (double)t + (double)c[i].desloc - vAt) > 2000.0 && c[i].ancoras > seg) seg = c[i].ancoras;
  if (c[v].ancoras < seg * VANTAGEM) return 0;
  if (!refinar(p, idx, n, c[v], nMarca, out)) *out = (CleanTransf){ c[v].escala, c[v].desloc };
  return 1;
}

int clean_ancoras_transf(CleanAncMatch *m, long t_ms, CleanTransf *out) {
  if (!m || !out || m->n <= 0) return 0;
  int nMarca = 0, ok = 0;
  for (int k = 0; k < m->n; k++) if (m->p[k].ancora + 1 > nMarca) nMarca = m->p[k].ancora + 1;
  char *marca = malloc((size_t)nMarca + 1);
  int *idx = malloc(sizeof *idx * (size_t)m->n);
  if (!marca || !idx) { free(marca); free(idx); return 0; }
  CleanTransf g;
  if (ajusteFilme(m, &g)) {
    int n = 0;
    for (int k = 0; k < m->n; k++) if (labs(m->p[k].t - t_ms) <= JANELA2_MS) idx[n++] = k;
    int perto = ancorasDistintas(m->p, idx, n, 0, 0, 0, marca, nMarca);
    int conc = ancorasDistintas(m->p, idx, n, 1, g.escala, (double)g.desloc_ms, marca, nMarca);
    if (perto >= 2 && conc >= perto * GLOBAL_LOCAL) { *out = g; ok = 1; }
  }
  for (int w = 0; !ok && w < 2; w++) {
    long jan = w ? JANELA2_MS : JANELA1_MS; int n = 0;
    for (int k = 0; k < m->n; k++) if (labs(m->p[k].t - t_ms) <= jan) idx[n++] = k;
    ok = melhorDesloc(m->p, idx, n, t_ms, nMarca, marca, out);
  }
  free(marca); free(idx);
  return ok;
}
