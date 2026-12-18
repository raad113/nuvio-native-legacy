// Ver cleanalinhar.h. Porte linha a linha do CleanStreamAligner.kt (Nuvio Clean).
#include "cleanalinhar.h"
#include "js.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define JANELAS 3
static const long JANELA_MS[JANELAS] = { 90000L, 4 * 60000L, 8 * 60000L };
#define MIN_FALAS_JANELA 15
#define TOLERANCIA_MS 400L
#define BIN_MS 200L
#define MAX_DESLOC_MS (20 * 60000L)
#define MEIO_BINS 6001                    // MAX_DESLOC_MS / BIN_MS + 1
#define MIN_PARTE 0.5
#define MIN_ENCAIXES 10
#define MIN_VANTAGEM 1.5
#define TOL_QUADROS 0.003
#define NESCALAS 5
static const double ESCALAS[NESCALAS] = { 1.0, 23.976 / 25.0, 25.0 / 23.976, 24.0 / 25.0, 25.0 / 24.0 };

// Math.round do Kotlin (roundToLong): meio para cima, tambem nos negativos
static long arred(double x) { return (long)floor(x + 0.5); }

long clean_transf_aplicar(CleanTransf t, long ms) {
  long v = arred((double)ms * t.escala + (double)t.desloc_ms);
  return v < 0 ? 0 : v;
}

static long labs_(long x) { return x < 0 ? -x : x; }

// Primeiro indice com v[i] >= alvo
static int limiteInf(const long *v, int n, long alvo) {
  int lo = 0, hi = n;
  while (lo < hi) { int m = (lo + hi) / 2; if (v[m] < alvo) lo = m + 1; else hi = m; }
  return lo;
}
// O valor de v mais perto de alvo (empate: o de antes)
static long maisPerto(const long *v, int n, long alvo) {
  int lo = 0, hi = n - 1;
  while (lo < hi) { int m = (lo + hi) / 2; if (v[m] < alvo) lo = m + 1; else hi = m; }
  long depois = v[lo], antes = lo > 0 ? v[lo - 1] : depois;
  return labs_(depois - alvo) < labs_(alvo - antes) ? depois : antes;
}

static int contar(const long *jan, int nj, const long *loc, int nl, double esc, long desl) {
  int c = 0;
  for (int i = 0; i < nj; i++) {
    long esperado = arred((double)jan[i] * esc + (double)desl);
    if (labs_(maisPerto(loc, nl, esperado) - esperado) <= TOLERANCIA_MS) c++;
  }
  return c;
}

static int cmpLong(const void *a, const void *b) { long x = *(const long *)a, y = *(const long *)b; return x < y ? -1 : x > y; }
static int cmpDouble(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

typedef struct { double esc; long desl; int encaixes; } Candidato;

static int naJanela(const long *jan, int nj, const long *loc, int nl, long t_ms, int *votos, CleanTransf *out,
                    double minParte, int minEncaixes) {
  Candidato cand[2 * NESCALAS]; int nc = 0;
  const int NB = 2 * MEIO_BINS + 1;
  for (int s = 0; s < NESCALAS; s++) {
    double esc = ESCALAS[s];
    memset(votos, 0, sizeof *votos * (size_t)NB);
    int algum = 0;
    for (int i = 0; i < nj; i++) {
      double esc_r = (double)jan[i] * esc;
      int de = limiteInf(loc, nl, arred(esc_r - MAX_DESLOC_MS)), ate = limiteInf(loc, nl, arred(esc_r + MAX_DESLOC_MS));
      for (int k = de; k < ate; k++) {
        long idx = arred(((double)loc[k] - esc_r) / BIN_MS) + MEIO_BINS;
        if (idx >= 0 && idx < NB) { votos[idx]++; algum = 1; }
      }
    }
    if (!algum) continue;
#define NOTA(k) (votos[k] + ((k) > 0 ? votos[(k) - 1] : 0) + ((k) + 1 < NB ? votos[(k) + 1] : 0))
    int topo = -1, notaTopo = -1;
    for (int k = 0; k < NB; k++) { if (!votos[k]) continue; int n = NOTA(k); if (n > notaTopo) { notaTopo = n; topo = k; } }
    int seg = -1, notaSeg = -1;
    for (int k = 0; k < NB; k++) {
      if (!votos[k] || (long)abs(k - topo) * BIN_MS <= 2000L) continue;
      int n = NOTA(k); if (n > notaSeg) { notaSeg = n; seg = k; }
    }
#undef NOTA
    int ks[2] = { topo, seg };
    for (int j = 0; j < 2; j++) {
      if (ks[j] < 0) continue;
      long desl = (long)(ks[j] - MEIO_BINS) * BIN_MS;
      cand[nc++] = (Candidato){ esc, desl, contar(jan, nj, loc, nl, esc, desl) };
    }
  }
  if (!nc) return 0;
  int w = 0;
  for (int i = 1; i < nc; i++) if (cand[i].encaixes > cand[w].encaixes) w = i;
  // Candidatos que poem a cena em outro lugar competem; quase a mesma razao no mesmo lugar concorda
  double emW = cand[w].esc * (double)t_ms + (double)cand[w].desl;
  int vice = 0;
  for (int i = 0; i < nc; i++)
    if (fabs(cand[i].esc * (double)t_ms + (double)cand[i].desl - emW) > 2000.0 && cand[i].encaixes > vice) vice = cand[i].encaixes;
  int preciso = (int)((double)nj * minParte); if (preciso < minEncaixes) preciso = minEncaixes;
  if (cand[w].encaixes < preciso) return 0;
  // Algumas falas se encaixam por acaso em qualquer deslocamento: a vantagem tem que sobrar
  long vao = loc[nl - 1] - loc[0]; if (vao < 1) vao = 1;
  double porFala = 2.0 * TOLERANCIA_MS * nl / (double)vao; if (porFala > 1.0) porFala = 1.0;
  double acaso = nj * porFala, viceAcima = vice - acaso; if (viceAcima < 0) viceAcima = 0;
  if (cand[w].encaixes - acaso < viceAcima * MIN_VANTAGEM) return 0;
  // Refina com a mediana dos pares que se encaixaram
  double *res = malloc(sizeof *res * (size_t)nj); int nr = 0;
  if (!res) return 0;
  for (int i = 0; i < nj; i++) {
    double esperado = (double)jan[i] * cand[w].esc + (double)cand[w].desl;
    double d = (double)maisPerto(loc, nl, arred(esperado)) - esperado;
    if (fabs(d) <= TOLERANCIA_MS) res[nr++] = d;
  }
  qsort(res, (size_t)nr, sizeof *res, cmpDouble);
  out->escala = cand[w].esc;
  out->desloc_ms = cand[w].desl + (nr ? arred(res[nr / 2]) : 0);
  free(res);
  return 1;
}

static int mesmasFalas(const CleanRef *a, const CleanRef *b) {
  if (a->n != b->n) return 0;
  for (int i = 0; i < a->n; i++) if (a->falas[i].ini != b->falas[i].ini || a->falas[i].fim != b->falas[i].fim) return 0;
  return 1;
}

int clean_transf_em(const CleanRef *local, const CleanRef *marcada, long t_ms, CleanTransf *out) {
  if (!local || !marcada || !out) return 0;
  if (mesmasFalas(local, marcada)) { out->escala = 1.0; out->desloc_ms = 0; return 1; }
  if (local->n < MIN_FALAS_JANELA || marcada->n <= 0) return 0;
  long *loc = malloc(sizeof *loc * (size_t)local->n), *jan = malloc(sizeof *jan * (size_t)marcada->n);
  int *votos = malloc(sizeof *votos * (size_t)(2 * MEIO_BINS + 1)), achou = 0;
  if (loc && jan && votos) {
    for (int i = 0; i < local->n; i++) loc[i] = local->falas[i].ini;
    qsort(loc, (size_t)local->n, sizeof *loc, cmpLong);
    for (int j = 0; j < JANELAS && !achou; j++) {
      int nj = 0;
      for (int i = 0; i < marcada->n; i++) if (labs_(marcada->falas[i].ini - t_ms) <= JANELA_MS[j]) jan[nj++] = marcada->falas[i].ini;
      if (nj < MIN_FALAS_JANELA) continue;
      achou = naJanela(jan, nj, loc, local->n, t_ms, votos, out, MIN_PARTE, MIN_ENCAIXES);
    }
  }
  free(loc); free(jan); free(votos);
  return achou;
}

// Um deslocamento (e razao de quadros) para o filme inteiro: legendas de linhas cortadas de outro
// jeito (o ingles baixado contra uma embutida em outra lingua) se encaixam pouco perto de um
// momento, mas no filme todo o deslocamento certo sobressai. Um quarto das falas (e 60) tem de
// concordar. Porte de wholeFilmTransform.
#define FILME_MIN_PARTE 0.25
#define FILME_MIN_ENCAIXES 60
int clean_transf_filme(const CleanRef *local, const CleanRef *outra, CleanTransf *out) {
  if (!local || !outra || !out) return 0;
  if (mesmasFalas(local, outra)) { out->escala = 1.0; out->desloc_ms = 0; return 1; }
  if (local->n < FILME_MIN_ENCAIXES || outra->n < FILME_MIN_ENCAIXES) return 0;
  long *loc = malloc(sizeof *loc * (size_t)local->n), *jan = malloc(sizeof *jan * (size_t)outra->n);
  int *votos = malloc(sizeof *votos * (size_t)(2 * MEIO_BINS + 1)), achou = 0;
  if (loc && jan && votos) {
    for (int i = 0; i < local->n; i++) loc[i] = local->falas[i].ini;
    for (int i = 0; i < outra->n; i++) jan[i] = outra->falas[i].ini;
    qsort(loc, (size_t)local->n, sizeof *loc, cmpLong);
    qsort(jan, (size_t)outra->n, sizeof *jan, cmpLong);
    achou = naJanela(jan, outra->n, loc, local->n, jan[outra->n / 2], votos, out, FILME_MIN_PARTE, FILME_MIN_ENCAIXES);
  }
  free(loc); free(jan); free(votos);
  return achou;
}

int clean_transf_quadros(long dur_local_ms, long dur_marcada_ms, CleanTransf *out) {
  if (dur_local_ms <= 0 || dur_marcada_ms <= 0 || !out) return 0;
  double r = (double)dur_local_ms / (double)dur_marcada_ms;
  for (int s = 1; s < NESCALAS; s++)
    if (fabs(r - ESCALAS[s]) / ESCALAS[s] < TOL_QUADROS) { out->escala = ESCALAS[s]; out->desloc_ms = 0; return 1; }
  return 0;
}

// --- clean_posicionar ---------------------------------------------------------------------
static const CleanRef *acharRef(const CleanRefDe *refs, int nrefs, const char *id) {
  for (int i = 0; i < nrefs; i++) if (refs[i].ref_id && !strcmp(refs[i].ref_id, id)) return refs[i].ref;
  return NULL;
}
static void mover(CleanItem *it, CleanTransf t, long ini, long fim) {
  long a = clean_transf_aplicar(t, ini), b = clean_transf_aplicar(t, fim);
  it->ini_ms = a; it->fim_ms = b < a + 500 ? a + 500 : b;
}
static void deslocar(CleanItem *it, long d, long ini, long fim) {
  CleanTransf t = { 1.0, d }; mover(it, t, ini, fim);
}
typedef struct { long t, d; } Emprestador;
static int cmpEmp(const void *a, const void *b) { long x = ((const Emprestador *)a)->t, y = ((const Emprestador *)b)->t; return x < y ? -1 : x > y; }

int clean_posicionar(CleanItem *v, int n, unsigned char *como, const CleanRef *local, long dur_local_ms,
                     const CleanRefDe *refs, int nrefs, const CleanCorrecao *cor, int ncor,
                     int tem_aprendido, long aprendido_ms, long *mediana_ms) {
  return clean_posicionar_dlg(v, n, como, local, dur_local_ms, refs, nrefs, cor, ncor, tem_aprendido, aprendido_ms, NULL, mediana_ms);
}
int clean_posicionar_dlg(CleanItem *v, int n, unsigned char *como, const CleanRef *local, long dur_local_ms,
                         const CleanRefDe *refs, int nrefs, const CleanCorrecao *cor, int ncor,
                         int tem_aprendido, long aprendido_ms, const CleanDialogo *dlg, long *mediana_ms) {
  if (n <= 0) return 0;
  long *ini0 = malloc(sizeof *ini0 * (size_t)n), *fim0 = malloc(sizeof *fim0 * (size_t)n);
  Emprestador *emp = malloc(sizeof *emp * (size_t)n);
  if (!ini0 || !fim0 || !emp) { free(ini0); free(fim0); free(emp); return 0; }
  int alinhados = 0, nemp = 0;
  long durLista = 0;   // itens sem durationMs usam a da lista (como o stage 1 fazia)
  for (int i = 0; i < n; i++) { ini0[i] = v[i].ini_ms; fim0[i] = v[i].fim_ms; como[i] = CLEAN_COMO_NADA; if (!durLista) durLista = v[i].dur_ms; }
  if (mediana_ms) *mediana_ms = CLEAN_SEM_MEDIANA;
  // 1. Com impressao digital
  for (int i = 0; i < n; i++) {
    if (!v[i].ref_id[0]) continue;
    const CleanRef *r = acharRef(refs, nrefs, v[i].ref_id);
    CleanTransf t;
    if (local && r && clean_transf_em(local, r, ini0[i], &t)) { mover(&v[i], t, ini0[i], fim0[i]); como[i] = CLEAN_COMO_DIGITAL; }
    else if (clean_transf_quadros(dur_local_ms, r && r->dur_ms > 0 ? r->dur_ms : v[i].dur_ms ? v[i].dur_ms : durLista, &t)) { mover(&v[i], t, ini0[i], fim0[i]); como[i] = CLEAN_COMO_QUADROS; }
  }
  // 2a. Sem: pelo dialogo (stage 2b)
  for (int i = 0; i < n && dlg && dlg->mapa; i++) {
    if (v[i].ref_id[0]) continue;
    long a = dlg->mapa(dlg->u, ini0[i]), b = dlg->mapa(dlg->u, fim0[i]);
    if (a < 0 || b < 0) continue;
    v[i].ini_ms = a; v[i].fim_ms = b < a + 500 ? a + 500 : b; como[i] = CLEAN_COMO_DIALOGO;
  }
  // 2b. Sem: correcao compartilhada
  for (int i = 0; i < n && local; i++) {
    if (v[i].ref_id[0] || como[i] != CLEAN_COMO_NADA) continue;
    for (int k = 0; k < ncor; k++) {
      const CleanRef *r = acharRef(refs, nrefs, cor[k].ref_id);
      CleanTransf t;
      if (!r || !clean_transf_em(local, r, ini0[i] + cor[k].desloc_ms, &t)) continue;
      mover(&v[i], t, ini0[i] + cor[k].desloc_ms, fim0[i] + cor[k].desloc_ms); como[i] = CLEAN_COMO_CORRECAO;
      break;
    }
  }
  for (int i = 0; i < n; i++)
    if (como[i] == CLEAN_COMO_DIGITAL || como[i] == CLEAN_COMO_CORRECAO || como[i] == CLEAN_COMO_DIALOGO) { alinhados++; emp[nemp++] = (Emprestador){ ini0[i], v[i].ini_ms - ini0[i] }; }
  qsort(emp, (size_t)nemp, sizeof *emp, cmpEmp);
  // 3. Sem: aprendido (nada alinhado), quadros, emprestimo
  for (int i = 0; i < n; i++) {
    if (v[i].ref_id[0] || como[i] != CLEAN_COMO_NADA) continue;
    CleanTransf t;
    if (clean_transf_quadros(dur_local_ms, v[i].dur_ms ? v[i].dur_ms : durLista, &t)) { mover(&v[i], t, ini0[i], fim0[i]); como[i] = CLEAN_COMO_QUADROS; continue; }
    if (!alinhados && tem_aprendido) { deslocar(&v[i], aprendido_ms, ini0[i], fim0[i]); como[i] = CLEAN_COMO_APRENDIDO; continue; }
    if (!nemp) continue;
    long x = ini0[i];
    const Emprestador *antes = NULL, *depois = NULL;
    for (int k = 0; k < nemp; k++) { if (emp[k].t <= x) antes = &emp[k]; if (emp[k].t >= x && !depois) depois = &emp[k]; }
    long d; int ok = 1;
    if (antes && depois && depois->t > antes->t) d = antes->d + (long)((double)(depois->d - antes->d) * (double)(x - antes->t) / (double)(depois->t - antes->t));
    else {
      const Emprestador *e = antes && depois ? antes : antes ? antes : depois;
      ok = (x > e->t ? x - e->t : e->t - x) <= CLEAN_EMPRESTA_MAX_MS; d = e->d;
    }
    if (ok) { deslocar(&v[i], d, ini0[i], fim0[i]); como[i] = CLEAN_COMO_EMPRESTADO; }
  }
  // Mediana do deslocamento dos sem impressao digital
  if (alinhados && mediana_ms) {
    int m = 0;
    for (int i = 0; i < n; i++) if (!v[i].ref_id[0]) emp[m++].t = v[i].ini_ms - ini0[i];
    qsort(emp, (size_t)m, sizeof *emp, cmpEmp);
    if (m) *mediana_ms = emp[m / 2].t;
  }
  free(ini0); free(fim0); free(emp);
  return alinhados;
}

// --- Lendo a resposta do servidor -----------------------------------------------------------
int clean_correcoes(const char *json, CleanCorrecao *out, int max) {
  int n = 0;
  if (!json) return 0;
  for (const char *p = js_array(json, NULL, "corrections"); p && n < max; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    if (!f || *p != '{') continue;
    char ref[24] = "";
    js_texto(p, f, "refId", ref, sizeof ref);
    if (!clean_ref_id_valido(ref) || !js_tem(p, f, "offsetMs")) continue;
    memcpy(out[n].ref_id, ref, 17);
    out[n].desloc_ms = (long)js_num(p, f, "offsetMs", 0);
    n++;
  }
  return n;
}

static int cmpFala(const void *a, const void *b) {
  const CleanFala *x = a, *y = b;
  if (x->ini != y->ini) return x->ini < y->ini ? -1 : 1;
  return x->fim < y->fim ? -1 : x->fim > y->fim;
}

int clean_ref_extrair(const char *json, CleanRef *out) {
  memset(out, 0, sizeof *out);
  if (!json) return 0;
  int cap = 1024, n = 0;
  CleanFala *v = malloc(sizeof *v * (size_t)cap);
  if (!v) return 0;
  // js_array so anda em listas de objetos/textos: os pares [ini,fim] sao lidos aqui mesmo
  const char *p = strstr(json, "\"cues\"");
  if (p) { p += 6; while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; }
  if (!p || *p++ != ':') { free(v); return 0; }
  while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
  if (*p++ != '[') { free(v); return 0; }
  for (;;) {
    while (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    if (*p != '[') break;
    char *e; long a = strtol(p + 1, &e, 10);
    while (*e == ' ' || *e == ',') e++;
    long b = strtol(e, &e, 10);
    while (*e == ' ') e++;
    if (*e != ']') break;
    p = e + 1;
    if (a < 0 || b <= a) continue;
    if (n == cap) { CleanFala *w = realloc(v, sizeof *v * (size_t)(cap *= 2)); if (!w) break; v = w; }
    v[n].ini = a; v[n].fim = b; n++;
  }
  qsort(v, (size_t)n, sizeof *v, cmpFala);
  int m = 0;
  for (int i = 0; i < n; i++) if (!m || v[i].ini != v[m - 1].ini || v[i].fim != v[m - 1].fim) v[m++] = v[i];
  if (m > CLEAN_REF_MAX_FALAS) m = CLEAN_REF_MAX_FALAS;
  if (m < CLEAN_REF_MIN_FALAS) { free(v); return 0; }
  out->falas = v; out->n = m;
  out->dur_ms = (long)js_num(json, NULL, "durationMs", 0);
  return 1;
}
