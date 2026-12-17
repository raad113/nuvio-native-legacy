// Nuvio Clean Legacy: the opening animation's timing and the play mark's outline
// (src/cleanaberturaregras.c, ported from CleanStreamOpeningIntro.kt).   bash tests/cleanaberturaregras.sh
#include "../src/cleanaberturaregras.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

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

// Any button or tap skips the opening and is used up: its key-up and repeats too, and a tap's
// finger and made-up mouse events until the finger lifts
static void engolir(void) {
  CabEngolir e = { 0 };
  assert(cab_evento(&e, 1, CAB_EV_TECLA_DESCE, 0, 40, 0) == CAB_PULA);
  assert(cab_evento(&e, 0, CAB_EV_TECLA_DESCE, 0, 40, 1) == CAB_ENGOLE);    // repeat
  assert(cab_evento(&e, 0, CAB_EV_TECLA_SOBE, 0, 40, 0) == CAB_ENGOLE);
  assert(cab_evento(&e, 0, CAB_EV_TECLA_SOBE, 0, 40, 0) == CAB_PASSA);     // only once
  assert(cab_evento(&e, 0, CAB_EV_TECLA_DESCE, 0, 41, 0) == CAB_PASSA);
  // A lost key-up: the next real press of that key clears it (hold-OK keeps working)
  assert(cab_evento(&e, 1, CAB_EV_TECLA_DESCE, 0, 40, 0) == CAB_PULA);
  assert(cab_evento(&e, 0, CAB_EV_TECLA_DESCE, 0, 40, 0) == CAB_PASSA);
  assert(cab_evento(&e, 0, CAB_EV_TECLA_SOBE, 0, 40, 0) == CAB_PASSA);
  // Touch (SDL sends the made-up mouse press first): the whole tap is swallowed
  assert(cab_evento(&e, 1, CAB_EV_MOUSE_DESCE, 1, 0, 0) == CAB_PULA);
  assert(cab_evento(&e, 0, CAB_EV_TOQUE_DESCE, 0, 0, 0) == CAB_ENGOLE);
  assert(cab_evento(&e, 0, CAB_EV_MOUSE_SOBE, 1, 0, 0) == CAB_ENGOLE);
  assert(cab_evento(&e, 0, CAB_EV_TOQUE_SOBE, 0, 0, 0) == CAB_ENGOLE);
  assert(cab_evento(&e, 0, CAB_EV_TOQUE_DESCE, 0, 0, 0) == CAB_PASSA);     // the next tap is a tap
  // A real mouse click: swallowed down and up
  assert(cab_evento(&e, 1, CAB_EV_MOUSE_DESCE, 0, 0, 0) == CAB_PULA);
  assert(cab_evento(&e, 0, CAB_EV_MOUSE_SOBE, 0, 0, 0) == CAB_ENGOLE);
  assert(cab_evento(&e, 0, CAB_EV_MOUSE_SOBE, 0, 0, 0) == CAB_PASSA);
  // Pointer moves and wheel while it plays: swallowed, after: passed
  assert(cab_evento(&e, 1, CAB_EV_PONTEIRO, 0, 0, 0) == CAB_ENGOLE);
  assert(cab_evento(&e, 0, CAB_EV_PONTEIRO, 0, 0, 0) == CAB_PASSA);
}

// "Made with ♥ by Raad": the heart is drawn on its own (fonts other than Inter lack it); Arabic
// reads right to left, so its first part goes on the right
static void credito(void) {
  char e[64], d[64];
  assert(cab_credito("Made with \xe2\x99\xa5 by Raad", e, sizeof e, d, sizeof d) == 1);
  assert(!strcmp(e, "Made with") && !strcmp(d, "by Raad"));
  const char *ar = "\xd8\xb5\xd9\x8f\xd9\x86\xd8\xb9 \xd8\xa8\xd9\x80 \xe2\x99\xa5 \xd8\xa8\xd9\x88\xd8\xa7\xd8\xb3\xd8\xb7\xd8\xa9 \xd8\xb1\xd8\xb9\xd8\xaf";
  assert(cab_credito(ar, e, sizeof e, d, sizeof d) == 1);
  assert(!strncmp(e, "\xd8\xa8\xd9\x88", 4) && !strncmp(d, "\xd8\xb5", 2));
  assert(cab_credito("no heart", e, sizeof e, d, sizeof d) == 0 && !strcmp(e, "no heart"));
}

int main(void) {
  engolir(); credito();
  fases(); contorno();
  printf("ok: cleanaberturaregras (4 tests)\n");
  return 0;
}
