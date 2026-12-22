// Thread ranks (fioprio.h): a frame every 16 ms with 3 ms of work, all on one core with 4 busy threads.
// Same rank = the frame waits its turn; background rank = it does not. Needs the right to raise a rank (root).
#include "../src/fioprio.h"
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
static atomic_int fim, rebaixa;
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void *ocupado(void *u) {
  (void)u;
  if (rebaixa) { fioprio_fundo(); assert(getpriority(PRIO_PROCESS, (id_t)fioprio_tid()) == FIOPRIO_FUNDO); }
  while (!fim) for (volatile int i = 0; i < 100000; i++) { }
  return NULL;
}
static double pior(int reb) {
  pthread_t t[4]; double p = 0, cpu, fila, filaP = 0;
  fim = 0; rebaixa = reb;
  for (int i = 0; i < 4; i++) assert(!pthread_create(&t[i], NULL, ocupado, NULL));   // inherits our rank
  if (reb) fioprio_desenho();
  usleep(100000); fioprio_medir(&cpu, &fila);
  for (int q = 0; q < 200; q++) {
    double a = ms(), d;
    while (1) { struct timespec c; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &c); static double ini; double x = c.tv_sec * 1e3 + c.tv_nsec / 1e6;
      if (ini == 0) ini = x;
      if (x - ini >= 3) { ini = 0; break; } }
    d = ms() - a; fioprio_medir(&cpu, &fila);
    if (d > p) { p = d; filaP = fila; }
    if (d < 16) usleep((useconds_t)((16 - d) * 1000));
  }
  fim = 1; for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
  printf("%s: worst 3 ms frame took %.1f ms (waiting for the core %.1f)\n", reb ? "background rank" : "same rank      ", p, filaP);
  return p;
}
int main(void) {
  cpu_set_t c; CPU_ZERO(&c); CPU_SET(sched_getcpu(), &c); sched_setaffinity(0, sizeof c, &c);
  if (setpriority(PRIO_PROCESS, 0, -4)) { puts("fioprio: skipped (can't raise a rank here)"); return 0; }
  double a = pior(0), b = pior(1);
  assert(b < a);
  setpriority(PRIO_PROCESS, 0, 19); fioprio_fundo(); assert(getpriority(PRIO_PROCESS, 0) == 19);   // never raised
  puts("fioprio: ok"); return 0;
}
