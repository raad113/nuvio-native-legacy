// Nuvio Clean Legacy: lining skips up between two copies of a film (src/cleanalinhar.c).
// Cases ported from Nuvio Clean's CleanStreamAlignerTest.kt (a made-up film; the random
// line lengths come from a small generator of our own, so the numbers differ, the cases don't).
//
//   bash tests/cleanalinhar.sh
#include "../src/cleanalinhar.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long semente;
static long sorteio(long de, long ate) {            // [de, ate)
  semente = semente * 6364136223846793005UL + 1442695040888963407UL;
  return de + (long)((semente >> 33) % (unsigned long)(ate - de));
}
static double sorteio01(void) { return (double)sorteio(0, 1000000) / 1000000.0; }

// A film's subtitle line times: lines of 1-5 s with gaps of 0.3-8 s
static int filme(CleanFala *v, unsigned long s, int linhas) {
  semente = s; long t = 30000;
  for (int i = 0; i < linhas; i++) {
    v[i].ini = t; v[i].fim = t + sorteio(1000, 5000); t = v[i].fim + sorteio(300, 8000);
  }
  return linhas;
}
// The same film as another release: 25 fps instead of 23.976, 5 s of extra logo at the
// start, a 30 s scene added at 40 minutes (times in the original copy)
static long outra(long t) {
  long extra = t >= 40 * 60000L ? 30000L : 0L;
  return (long)((double)(t + extra) * (23.976 / 25.0)) + 5000L;
}
static const long CENAS[5] = { 20 * 60000L, 39 * 60000L, 41 * 60000L, 65 * 60000L, 90 * 60000L };

static void alinhadas(const CleanRef *local, const CleanRef *marcada) {
  for (int i = 0; i < 5; i++) {
    CleanTransf t;
    assert(clean_transf_em(local, marcada, CENAS[i], &t) == 1);
    long d = clean_transf_aplicar(t, CENAS[i]) - outra(CENAS[i]);
    if (d < -700 || d > 700) { fprintf(stderr, "cena %ld: %ld ms off\n", CENAS[i], d); assert(0); }
  }
}

static CleanFala A[1200], B[1200];

static void outra_versao(void) {
  int n = filme(A, 7, 1200);
  for (int i = 0; i < n; i++) { B[i].ini = outra(A[i].ini); B[i].fim = outra(A[i].fim); }
  CleanRef local = { B, n, 0 }, marcada = { A, n, 0 };
  alinhadas(&local, &marcada);
}

static void outro_arquivo_de_legenda(void) {
  // 15 % of lines missing and every line up to 0.2 s off
  int n = filme(A, 7, 1200), m = 0;
  semente = 3;
  for (int i = 0; i < n; i++) {
    if (sorteio01() <= 0.15) continue;
    long j = sorteio(-200, 200);
    B[m].ini = outra(A[i].ini) + j; B[m].fim = outra(A[i].fim) + j; m++;
  }
  CleanRef local = { B, m, 0 }, marcada = { A, n, 0 };
  alinhadas(&local, &marcada);
}

static void outro_filme(void) {
  int n = filme(A, 7, 1200), m = filme(B, 99, 1200);
  CleanRef marcada = { A, n, 0 }, outro = { B, m, 0 };
  CleanTransf t;
  assert(clean_transf_em(&outro, &marcada, 30 * 60000L, &t) == 0);
}

static void mesma_copia(void) {
  int n = filme(A, 7, 1200);
  memcpy(B, A, sizeof A[0] * (size_t)n);
  CleanRef a = { A, n, 0 }, b = { B, n, 0 };
  CleanTransf t;
  assert(clean_transf_em(&a, &b, 1234567L, &t) == 1);
  assert(t.escala == 1.0 && t.desloc_ms == 0 && clean_transf_aplicar(t, 1234567L) == 1234567L);
}

static void poucas_falas(void) {
  int n = filme(A, 7, 1200);
  CleanRef local = { A, 14, 0 }, marcada = { A + 1, n - 1, 0 };
  CleanTransf t;
  assert(clean_transf_em(&local, &marcada, 60000L, &t) == 0);
}

static void quadros(void) {
  long f = 7200000L, pal = (long)(f * 23.976 / 25.0);
  CleanTransf t;
  assert(clean_transf_quadros(pal, f, &t) == 1);
  long d = clean_transf_aplicar(t, 3600000L) - (long)(3600000.0 * 23.976 / 25.0);
  assert(d >= -50 && d <= 50);
  assert(clean_transf_quadros(f, f, &t) == 0);
  assert(clean_transf_quadros(f + 120000L, f, &t) == 0);
  assert(clean_transf_quadros(0, f, &t) == 0);
}

// --- Task 2: placing items on this copy ---
static CleanItem item(long ini, long fim, const char *ref) {
  CleanItem c; memset(&c, 0, sizeof c); c.ini_ms = ini; c.fim_ms = fim;
  if (ref) snprintf(c.ref_id, sizeof c.ref_id, "%s", ref);
  return c;
}
// A marked copy A and this copy = A moved by `d` ms
static void copias(long d, CleanRef *marcada, CleanRef *local) {
  int n = filme(A, 7, 1200);
  for (int i = 0; i < n; i++) { B[i].ini = A[i].ini + d; B[i].fim = A[i].fim + d; }
  *marcada = (CleanRef){ A, n, 0 }; *local = (CleanRef){ B, n, 0 };
}
#define REF1 "8250fa053ad5fd8f"
#define REF2 "0123456789abcdef"

static void troia(void) {
  CleanRef m, l; copias(30000, &m, &l);
  CleanItem v[6] = { item(455374, 459374, REF1), item(508509, 512512, 0), item(729170, 763867, 0),
                     item(751196, 764338, 0), item(903159, 931048, 0), item(938642, 954483, 0) };
  CleanItem o[6]; memcpy(o, v, sizeof v);
  unsigned char como[6]; long med = 0;
  CleanRefDe refs[1] = { { REF1, &m } };
  assert(clean_posicionar(v, 6, como, &l, 0, refs, 1, NULL, 0, 0, 0, &med) == 1);
  assert(como[0] == CLEAN_COMO_DIGITAL);
  long d0 = v[0].ini_ms - o[0].ini_ms; assert(d0 >= 29600 && d0 <= 30400);
  for (int i = 1; i < 6; i++) {
    assert(como[i] == CLEAN_COMO_EMPRESTADO);
    assert(v[i].ini_ms - o[i].ini_ms == d0 && v[i].fim_ms - o[i].fim_ms == d0);
  }
  assert(med == d0);
}

static void entre_dois(void) {
  CleanRef m, l; copias(0, &m, &l);
  // Two lenders by fingerprint: marked copies moved -10 s / -40 s, so +10 s at 100 s and +40 s at 3700 s
  static CleanFala C[1200], D[1200];
  for (int i = 0; i < m.n; i++) { C[i].ini = A[i].ini - 10000; C[i].fim = A[i].fim - 10000; D[i].ini = A[i].ini - 40000; D[i].fim = A[i].fim - 40000; }
  CleanRef r1 = { C, m.n, 0 }, r2 = { D, m.n, 0 };
  CleanRefDe refs[2] = { { REF1, &r1 }, { REF2, &r2 } };
  CleanItem v[3] = { item(100000, 104000, REF1), item(1900000, 1904000, 0), item(3700000, 3704000, REF2) };
  unsigned char como[3]; long med = 0;
  assert(clean_posicionar(v, 3, como, &l, 0, refs, 2, NULL, 0, 0, 0, &med) == 2);
  assert(como[1] == CLEAN_COMO_EMPRESTADO);
  long d = v[1].ini_ms - 1900000; assert(d >= 24800 && d <= 25200);
}

static void um_lado(long t, int espera) {
  CleanRef m, l; copias(5000, &m, &l);
  CleanRefDe refs[1] = { { REF1, &m } };
  CleanItem v[2] = { item(100000, 104000, REF1), item(t, t + 4000, 0) };
  unsigned char como[2]; long med = 0;
  clean_posicionar(v, 2, como, &l, 0, refs, 1, NULL, 0, 0, 0, &med);
  if (espera) { assert(como[1] == CLEAN_COMO_EMPRESTADO); assert(v[1].ini_ms - t >= 4600 && v[1].ini_ms - t <= 5400); }
  else { assert(como[1] == CLEAN_COMO_NADA); assert(v[1].ini_ms == t); }
}
static void um_lado_dentro(void) { um_lado(699000, 1); um_lado(700000, 1); }
static void um_lado_fora(void) { um_lado(700001, 0); }

static void quadros_nao_empresta(void) {
  long durMarcada = 7200000L, durLocal = (long)(durMarcada * 23.976 / 25.0);
  CleanItem v[2] = { item(100000, 104000, REF1), item(400000, 404000, 0) };
  // The marked copy's length comes only with the fingerprint (no item has its own), so the
  // item without one has no frame rate of its own and could only borrow
  CleanRef so = { NULL, 0, durMarcada };
  unsigned char como[2]; long med = 0;
  CleanRefDe refs[1] = { { REF1, &so } };
  assert(clean_posicionar(v, 2, como, NULL, durLocal, refs, 1, NULL, 0, 0, 0, &med) == 0);
  assert(como[0] == CLEAN_COMO_QUADROS && como[1] == CLEAN_COMO_NADA && v[1].ini_ms == 400000);
}

static void aprendido(void) {
  CleanItem v[2] = { item(100000, 104000, REF1), item(400000, 404000, 0) };
  unsigned char como[2]; long med = 0;
  CleanRefDe refs[1] = { { REF1, NULL } };
  assert(clean_posicionar(v, 2, como, NULL, 0, refs, 1, NULL, 0, 1, -2000, &med) == 0);
  assert(como[1] == CLEAN_COMO_APRENDIDO && v[1].ini_ms == 398000 && v[1].fim_ms == 402000);
  assert(como[0] == CLEAN_COMO_NADA && v[0].ini_ms == 100000);
}

static void correcao(void) {
  CleanRef m, l; copias(0, &m, &l);
  CleanRefDe refs[1] = { { REF2, &m } };
  CleanCorrecao cor[1] = { { REF2, 3000 } };
  CleanItem v[2] = { item(100000, 104000, 0), item(300000, 304000, 0) };
  unsigned char como[2]; long med = 0;
  assert(clean_posicionar(v, 2, como, &l, 0, refs, 1, cor, 1, 0, 0, &med) == 2);
  assert(como[0] == CLEAN_COMO_CORRECAO && v[0].ini_ms == 103000 && v[1].ini_ms == 303000);
  assert(med == 3000);
}

// --- Stage 2b: the dialogue step ---
static long mais7(void *u, long t) { (void)u; return t >= 200000 && t <= 260000 ? t + 7000 : -1; }
static void dialogo_antes_da_correcao(void) {
  CleanRef m, l; copias(0, &m, &l);
  CleanRefDe refs[1] = { { REF2, &m } };
  CleanCorrecao cor[1] = { { REF2, 3000 } };
  CleanDialogo dlg = { mais7, NULL };
  CleanItem v[2] = { item(220000, 224000, 0), item(500000, 504000, 0) };
  unsigned char como[2]; long med = 0;
  assert(clean_posicionar_dlg(v, 2, como, &l, 0, refs, 1, cor, 1, 0, 0, &dlg, &med) == 2);
  assert(como[0] == CLEAN_COMO_DIALOGO && v[0].ini_ms == 227000 && v[0].fim_ms == 231000);
  assert(como[1] == CLEAN_COMO_CORRECAO && v[1].ini_ms == 503000);   // the dialogue does not say: correction
}
static void dialogo_empresta(void) {
  CleanDialogo dlg = { mais7, NULL };
  CleanItem v[2] = { item(220000, 224000, 0), item(600000, 604000, 0) };
  unsigned char como[2]; long med = 0;
  assert(clean_posicionar_dlg(v, 2, como, NULL, 0, NULL, 0, NULL, 0, 0, 0, &dlg, &med) == 1);
  assert(como[0] == CLEAN_COMO_DIALOGO && como[1] == CLEAN_COMO_EMPRESTADO && v[1].ini_ms == 607000);
  assert(med == 7000);
}

static void limites(void) {
  CleanRef m, l; copias(-5000, &m, &l);
  CleanRefDe refs[1] = { { REF1, &m } };
  CleanItem v[2] = { item(60000, 60100, REF1), item(200, 300, 0) };
  unsigned char como[2]; long med = 0;
  clean_posicionar(v, 2, como, &l, 0, refs, 1, NULL, 0, 0, 0, &med);
  assert(como[1] == CLEAN_COMO_EMPRESTADO);
  assert(v[1].ini_ms == 0 && v[1].fim_ms >= 500);
  assert(v[0].fim_ms >= v[0].ini_ms + 500);
}

static void palavras(void) {
  CleanRef m, l; copias(8000, &m, &l);
  CleanRefDe refs[1] = { { REF1, &m } };
  CleanItem v[2] = { item(500000, 501000, REF1), item(600000, 640000, 0) };
  v[0].audio = 1;
  unsigned char como[2]; long med = 0;
  assert(clean_posicionar(v, 2, como, &l, 0, refs, 1, NULL, 0, 0, 0, &med) == 1);
  assert(como[1] == CLEAN_COMO_EMPRESTADO && v[1].ini_ms - 600000 >= 7600);
}

// --- Task 3: reading corrections and fingerprints ---
static void ler_correcoes(void) {
  CleanCorrecao c[4];
  assert(clean_correcoes("{\"skips\":[],\"corrections\":[{\"refId\":\"0123456789abcdef\",\"offsetMs\":-1500},{\"refId\":\"bad\",\"offsetMs\":2}]}", c, 4) == 1);
  assert(!strcmp(c[0].ref_id, "0123456789abcdef") && c[0].desloc_ms == -1500);
  assert(clean_correcoes("{\"skips\":[]}", c, 4) == 0);
}
static void ler_ref(void) {
  char j[8192]; int k = snprintf(j, sizeof j, "{\"kind\":\"embedded\",\"durationMs\":7000000,\"cues\":[");
  for (int i = 59; i >= 0; i--) k += snprintf(j + k, sizeof j - (size_t)k, "%s[%d,%d]", i == 59 ? "" : ",", 10000 + i * 5000, i == 30 ? 9000 + i * 5000 : 12000 + i * 5000);
  k += snprintf(j + k, sizeof j - (size_t)k, ",[20000,22000]]}");   // a duplicate of line 2
  CleanRef r;
  assert(clean_ref_extrair(j, &r) == 1);
  assert(r.n == 59 && r.dur_ms == 7000000 && r.falas[0].ini == 10000 && r.falas[1].ini == 15000);
  for (int i = 1; i < r.n; i++) assert(r.falas[i].ini > r.falas[i - 1].ini);
  free(r.falas);
  k = snprintf(j, sizeof j, "{\"cues\":[");
  for (int i = 0; i < 40; i++) k += snprintf(j + k, sizeof j - (size_t)k, "%s[%d,%d]", i ? "," : "", i * 5000, i * 5000 + 2000);
  snprintf(j + k, sizeof j - (size_t)k, "]}");
  assert(clean_ref_extrair(j, &r) == 0);
  assert(clean_ref_extrair("not json", &r) == 0);
}

// --- Final review fixes ---
static void quadros_sem_duracao_propria(void) {        // #4: the list's known length covers items without one
  long durMarcada = 7200000L, durLocal = (long)(durMarcada * 23.976 / 25.0);
  CleanItem v[2] = { item(100000, 104000, 0), item(400000, 404000, 0) };
  v[0].dur_ms = durMarcada;
  unsigned char como[2]; long med = 0;
  clean_posicionar(v, 2, como, NULL, durLocal, NULL, 0, NULL, 0, 0, 0, &med);
  assert(como[0] == CLEAN_COMO_QUADROS && como[1] == CLEAN_COMO_QUADROS);
  assert(v[1].ini_ms == clean_transf_aplicar((CleanTransf){ 23.976 / 25.0, 0 }, 400000));
}
static void aprendido_depois_de_quadros(void) {        // #6: frame rate wins over the learned shift
  long durMarcada = 7200000L, durLocal = (long)(durMarcada * 23.976 / 25.0);
  CleanItem v[1] = { item(400000, 404000, 0) }; v[0].dur_ms = durMarcada;
  unsigned char como[1]; long med = 0;
  clean_posicionar(v, 1, como, NULL, durLocal, NULL, 0, NULL, 0, 1, -2000, &med);
  assert(como[0] == CLEAN_COMO_QUADROS);
}
static void sem_mediana_sem_itens_livres(void) {       // #6: nothing without a fingerprint = no median
  CleanRef m, l; copias(30000, &m, &l);
  CleanRefDe refs[1] = { { REF1, &m } };
  CleanItem v[1] = { item(455374, 459374, REF1) };
  unsigned char como[1]; long med = 12345;
  assert(clean_posicionar(v, 1, como, &l, 0, refs, 1, NULL, 0, 0, 0, &med) == 1);
  assert(med == CLEAN_SEM_MEDIANA);
}

// --- Stage 2b: one shift for the whole film (CleanStreamAlignerWholeFilmTest.kt) ---
static CleanFala E[1200], L[2600];
static int ingles(unsigned long seed) {
  semente = seed; long t = 60000;
  for (int i = 0; i < 900; i++) { t += 2000 + sorteio(0, 3000); E[i].ini = t; E[i].fim = t + 1500; }
  return 900;
}
static int cmpF(const void *a, const void *b) { long x = ((const CleanFala *)a)->ini, y = ((const CleanFala *)b)->ini; return x < y ? -1 : x > y; }
// Another language's lines for the same speech: shifted, about 45 % dropped, some split, some extra
static int outraLingua(const CleanFala *en, int n, long desl, unsigned long seed) {
  semente = seed; int m = 0;
  for (int i = 0; i < n; i++) {
    if (sorteio01() < 0.45) continue;
    long ini = en[i].ini + desl + sorteio(-150, 150);
    L[m].ini = ini; L[m].fim = en[i].fim + desl; m++;
    if (sorteio01() < 0.3) { L[m].ini = ini + 1200; L[m].fim = ini + 2400; m++; }
    if (sorteio01() < 0.2) { L[m].ini = ini + 700 + sorteio(0, 900); L[m].fim = ini + 1900; m++; }
  }
  qsort(L, (size_t)m, sizeof *L, cmpF);
  return m;
}
static void filme_inteiro(void) {
  int n = ingles(1), m = outraLingua(E, n, 2500, 2);
  CleanRef en = { E, n, 0 }, lo = { L, m, 0 };
  CleanTransf t;
  assert(clean_transf_filme(&lo, &en, &t) == 1);
  assert(t.desloc_ms >= 2200 && t.desloc_ms <= 2800 && fabs(t.escala - 1.0) < 0.001);
}
static void filme_quadros(void) {
  int n = ingles(3);
  static CleanFala S[900];
  for (int i = 0; i < n; i++) { S[i].ini = (long)(E[i].ini * 23.976 / 25.0); S[i].fim = (long)(E[i].fim * 23.976 / 25.0); }
  int m = outraLingua(S, n, -4000, 4);
  CleanRef en = { E, n, 0 }, lo = { L, m, 0 };
  CleanTransf t;
  assert(clean_transf_filme(&lo, &en, &t) == 1);
  assert(fabs(t.escala - 23.976 / 25.0) < 0.001);
}
static void filme_outro(void) {
  static CleanFala X[900];
  int n = ingles(5); memcpy(X, E, sizeof X[0] * (size_t)n);
  int m = ingles(6);
  CleanRef a = { X, n, 0 }, b = { E, m, 0 };
  CleanTransf t;
  assert(clean_transf_filme(&a, &b, &t) == 0);
}

int main(void) {
  filme_inteiro(); filme_quadros(); filme_outro();
  quadros_sem_duracao_propria(); aprendido_depois_de_quadros(); sem_mediana_sem_itens_livres();
  ler_correcoes(); ler_ref();
  troia(); entre_dois(); um_lado_dentro(); um_lado_fora(); quadros_nao_empresta(); aprendido();
  correcao(); limites(); palavras(); dialogo_antes_da_correcao(); dialogo_empresta();
  outra_versao(); outro_arquivo_de_legenda(); outro_filme(); mesma_copia(); poucas_falas(); quadros();
  printf("ok: cleanalinhar (25 tests)\n");
  return 0;
}
