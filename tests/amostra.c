// The slow-frame sampler: quiet on fast frames, names the slow function on slow ones.
#include "../src/amostra.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
__attribute__((noinline)) void funcaoLenta(double d) { double a = ms(); while (ms() - a < d) { } __asm__(""); }
__attribute__((noinline)) void quadro(double d) { amostra_quadro(); funcaoLenta(d); amostra_parar(); }
int main(void) {
  char l[800];
  amostra_quadro(); amostra_parar(); assert(!amostra_texto(l, sizeof l));   // off: nothing
  amostra_ligar(1);
  for (int i = 0; i < 20; i++) { quadro(4); amostra_guardar(); }
  assert(!amostra_texto(l, sizeof l));                                       // fast: never woke
  quadro(50); amostra_guardar(); quadro(3);
  usleep(30000);                                                              // stopped: no more samples
  assert(amostra_texto(l, sizeof l) > 0); puts(l);
  int n = atoi(strstr(l, "n=") + 2); assert(n >= 10 && n <= 21);
  assert(!amostra_texto(l, sizeof l));                                       // told once
  double a = ms(); for (int i = 0; i < 100000; i++) { amostra_quadro(); amostra_parar(); }
  printf("cost of a normal frame: %.4f ms\n", (ms() - a) / 100000);
  amostra_ligar(0); quadro(30); amostra_guardar(); assert(!amostra_texto(l, sizeof l));
  puts("amostra: ok"); return 0;
}
