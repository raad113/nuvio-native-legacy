// Nuvio Clean Legacy: lining skips up between two copies of a film (src/cleanalinhar.c).
// Cases ported from Nuvio Clean's CleanStreamAlignerTest.kt (a made-up film; the random
// line lengths come from a small generator of our own, so the numbers differ, the cases don't).
//
//   bash tests/cleanalinhar.sh
#include "../src/cleanalinhar.h"
#include <assert.h>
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

int main(void) {
  outra_versao(); outro_arquivo_de_legenda(); outro_filme(); mesma_copia(); poucas_falas(); quadros();
  printf("ok: cleanalinhar (6 tests)\n");
  return 0;
}
