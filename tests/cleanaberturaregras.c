// Nuvio Clean Legacy: the opening animation's timing and the play mark's outline
// (src/cleanaberturaregras.c, ported from CleanStreamOpeningIntro.kt).   bash tests/cleanaberturaregras.sh
#include "../src/cleanaberturaregras.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static int perto(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static void fases(void) {
  assert(cab_fase(100, 200, 300, CAB_LINEAR) == 0.0f);
  assert(cab_fase(400, 200, 300, CAB_LINEAR) == 1.0f);
  assert(perto(cab_fase(250, 200, 300, CAB_LINEAR), 0.5f, 1e-5f));
  // Each easing starts at 0, ends at 1 and never goes back
  for (int e = 0; e < CAB_N_CURVAS; e++) {
    assert(perto(cab_curva(e, 0.0f), 0.0f, 1e-4f) && perto(cab_curva(e, 1.0f), 1.0f, 1e-4f));
    float antes = -1.0f;
    for (int i = 0; i <= 100; i++) { float v = cab_curva(e, i / 100.0f); assert(v >= antes - 1e-4f); antes = v; }
  }
  // SoftInOut is symmetric about the middle; SoftOut is fast at first
  assert(perto(cab_curva(CAB_SUAVE, 0.5f), 0.5f, 0.01f));
  assert(cab_curva(CAB_SAIDA, 0.2f) > 0.5f);
  assert(cab_pop(0.0f) == 0.0f && perto(cab_pop(1.0f), 1.0f, 1e-5f) && cab_pop(0.5f) > 1.0f);
}

static void contorno(void) {
  CabPonto v[CAB_CONTORNO_MAX];
  int n = cab_contorno(100.0f, 16.0f, v, CAB_CONTORNO_MAX);
  assert(n > 20);
  for (int i = 0; i < n; i++) assert(v[i].x >= 0 && v[i].x <= 100 && v[i].y >= 0 && v[i].y <= 100);
  assert(perto(v[0].x, v[n - 1].x, 0.5f) && perto(v[0].y, v[n - 1].y, 0.5f));
  float c = cab_comprimento(v, n);
  assert(c > 200.0f && c < 258.0f);
  CabPonto meio = cab_ponto_em(v, n, 0.5f), ini = cab_ponto_em(v, n, 0.0f), fim = cab_ponto_em(v, n, 1.0f);
  assert(perto(ini.x, v[0].x, 0.01f) && perto(fim.x, v[n - 1].x, 0.01f));
  assert(meio.x > 40.0f);
}

int main(void) {
  fases(); contorno();
  printf("ok: cleanaberturaregras (2 tests)\n");
  return 0;
}
