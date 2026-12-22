// THREAD RANKS (Android) and what a slow frame waited for.
//
// SDL runs main() at nice -4 and Linux threads inherit the nice value of their creator, so every download,
// decode and JSON thread ran at the rank of the drawing thread; SDL_SetThreadPriority(NORMAL) changes
// nothing on Android (it only touches sched_priority, always 0 for SCHED_OTHER). On four weak cores
// they took the frame: pauses of 40-80 ms on Home, in whatever phase was running (22/12/2026).
#ifndef NV_FIOPRIO_H
#define NV_FIOPRIO_H
#if defined(NV_ANDROID) || defined(NV_FIOPRIO_TESTE)
#include <fcntl.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#define FIOPRIO_DESENHO (-8)   // THREAD_PRIORITY_URGENT_DISPLAY
#define FIOPRIO_FUNDO   4
static inline int fioprio_tid(void) { return (int)syscall(SYS_gettid); }
static inline void fioprio_desenho(void) { setpriority(PRIO_PROCESS, (id_t)fioprio_tid(), FIOPRIO_DESENHO); }
// Only ever lowers: a thread that already chose a lower rank keeps it.
static inline void fioprio_fundo(void) {
  int t = fioprio_tid();
  if (getpriority(PRIO_PROCESS, (id_t)t) < FIOPRIO_FUNDO) setpriority(PRIO_PROCESS, (id_t)t, FIOPRIO_FUNDO);
}
// Of the calling thread since the last call: ms on a core, and ms ready to run but waiting for one
// (-1 when the kernel doesn't tell). What is left of the frame was spent asleep: GPU, locks, disk.
static inline void fioprio_medir(double *cpu, double *fila) {
  static int fd = -2;
  static double cpuAnt, filaAnt;
  struct timespec ts;
  double c = 0, f = -1;
  char b[96];
  if (fd == -2) {
    snprintf(b, sizeof b, "/proc/self/task/%d/schedstat", fioprio_tid());
    fd = open(b, O_RDONLY | O_CLOEXEC);
  }
  if (!clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts)) c = ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
  if (fd >= 0) {
    ssize_t n = pread(fd, b, sizeof b - 1, 0);
    unsigned long long corre, espera;
    if (n > 0) { b[n] = 0; if (sscanf(b, "%llu %llu", &corre, &espera) == 2) f = espera / 1e6; }
  }
  *cpu = c - cpuAnt; cpuAnt = c;
  *fila = f < 0 ? -1 : f - filaAnt; if (f >= 0) filaAnt = f;
}
#else
static inline void fioprio_desenho(void) { }
static inline void fioprio_fundo(void) { }
static inline void fioprio_medir(double *cpu, double *fila) { *cpu = *fila = -1; }
#endif
#endif
