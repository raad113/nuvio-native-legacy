// Nuvio Clean Legacy: the slowest part of the update step (see perfupd.h). Main thread only.
#include "perfupd.h"
#include <SDL.h>

void perfupd_somar(PerfParte *pior, const char *nome, double ms) {
  if (!pior || !nome) return;
  if (!pior->nome || ms > pior->ms) { pior->nome = nome; pior->ms = ms; }
}

static Uint64 ultimo;
static PerfParte atual, terminado;
static double agoraMs(void) { return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency(); }

void perfupd_inicio(void) { ultimo = SDL_GetPerformanceCounter(); atual.nome = NULL; atual.ms = 0; }
void perfupd_marca(const char *nome) {
  Uint64 t = SDL_GetPerformanceCounter();
  if (ultimo) perfupd_somar(&atual, nome, (double)(t - ultimo) * 1000.0 / (double)SDL_GetPerformanceFrequency());
  ultimo = t;
}
void perfupd_fim(void) { perfupd_marca("resto"); terminado = atual; ultimo = 0; (void)agoraMs; }
const char *perfupd_pior(double *ms) {
  if (ms) *ms = terminado.ms;
  return terminado.nome ? terminado.nome : "-";
}
