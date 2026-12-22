#include "amostra.h"
#if defined(NV_ANDROID) || defined(NV_AMOSTRA_TESTE)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
#ifndef sigev_notify_thread_id
#define sigev_notify_thread_id _sigev_un._tid
#endif

#define N_AMO 48
#define N_CHA 10
#define N_PILHA 768            // words of stack looked at
typedef struct { uintptr_t pc; uintptr_t cha[N_CHA]; int n; } Amo;
static Amo amo[N_AMO], pior[N_AMO];
static volatile int nAmo;
static int nPior, ligada, pronta;   // pronta: 1 = timer made, -1 = this TV can't
static timer_t rel;
static const char *motivo = "off";
static uintptr_t baseNossa, codIni, codFim, pilhaFim;

static int acharNossa(struct dl_phdr_info *i, size_t s, void *u) {
  uintptr_t eu = (uintptr_t)&acharNossa & ~(uintptr_t)1;
  (void)s; (void)u;
  for (int k = 0; k < i->dlpi_phnum; k++) {
    uintptr_t a = i->dlpi_addr + i->dlpi_phdr[k].p_vaddr, b = a + i->dlpi_phdr[k].p_memsz;
    if (i->dlpi_phdr[k].p_type == PT_LOAD && (i->dlpi_phdr[k].p_flags & PF_X) && eu >= a && eu < b) {
      baseNossa = i->dlpi_addr; codIni = a; codFim = b; return 1;
    }
  }
  return 0;
}
// Async-signal-safe: reads registers and this thread's own stack, writes a fixed array.
#if defined(__clang__)
__attribute__((no_sanitize("address")))
#endif
static void colher(int sig, siginfo_t *si, void *uc_) {
  ucontext_t *uc = uc_;
  uintptr_t pc = 0, sp = 0, lr = 0;
  (void)sig; (void)si;
  if (nAmo >= N_AMO) return;
#if defined(__arm__)
  pc = uc->uc_mcontext.arm_pc; sp = uc->uc_mcontext.arm_sp; lr = uc->uc_mcontext.arm_lr;
#elif defined(__aarch64__)
  pc = uc->uc_mcontext.pc; sp = uc->uc_mcontext.sp; lr = uc->uc_mcontext.regs[30];
#elif defined(__x86_64__)
  pc = (uintptr_t)uc->uc_mcontext.gregs[REG_RIP]; sp = (uintptr_t)uc->uc_mcontext.gregs[REG_RSP];
#endif
  Amo *a = &amo[nAmo];
  a->pc = pc; a->n = 0;
  if (lr >= codIni && lr < codFim) a->cha[a->n++] = lr;
  sp &= ~(uintptr_t)(sizeof(uintptr_t) - 1);
  for (int k = 0; k < N_PILHA && a->n < N_CHA; k++, sp += sizeof(uintptr_t)) {
    if (sp + sizeof(uintptr_t) > pilhaFim) break;
    uintptr_t v = *(const volatile uintptr_t *)sp;
    if (v >= codIni && v < codFim) a->cha[a->n++] = v;
  }
  nAmo = nAmo + 1;
}
static void preparar(void) {
  struct sigaction sa, ant;
  struct sigevent ev;
  pthread_attr_t at;
  void *p = NULL; size_t t = 0;
  pronta = -1; motivo = "own code or stack not found";
  dl_iterate_phdr(acharNossa, NULL);
  if (!codFim || pthread_getattr_np(pthread_self(), &at)) return;
  if (!pthread_attr_getstack(&at, &p, &t)) pilhaFim = (uintptr_t)p + t;
  pthread_attr_destroy(&at);
  if (!pilhaFim) return;
  static const int SINAIS[] = { SIGPROF, SIGVTALRM, SIGUSR2 };
  int sig = 0;
  for (int i = 0; i < 3 && !sig; i++)   // never one somebody else uses
    if (!sigaction(SINAIS[i], NULL, &ant) && (ant.sa_handler == SIG_DFL || ant.sa_handler == SIG_IGN)) sig = SINAIS[i];
  if (!sig) { motivo = "no free signal"; return; }
  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = colher; sa.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;
  if (sigaction(sig, &sa, NULL)) { motivo = "signal refused"; return; }
  { sigset_t m; sigemptyset(&m); sigaddset(&m, sig); pthread_sigmask(SIG_UNBLOCK, &m, NULL); }
  memset(&ev, 0, sizeof ev);
  ev.sigev_notify = SIGEV_THREAD_ID; ev.sigev_signo = sig;
  ev.sigev_notify_thread_id = (pid_t)syscall(SYS_gettid);
  if (timer_create(CLOCK_MONOTONIC, &ev, &rel)) { motivo = "timer refused"; return; }
  pronta = 1; motivo = "on";
}
static void armar(int ini) {
  struct itimerspec t;
  memset(&t, 0, sizeof t);
  if (ini) { t.it_value.tv_nsec = AMOSTRA_INI_MS * 1000000L; t.it_interval.tv_nsec = AMOSTRA_PASSO_MS * 1000000L; }
  timer_settime(rel, 0, &t, NULL);
}
void amostra_ligar(int sim) {
  if (sim && !pronta) { preparar(); printf("[nuvioclean] slow-frame recorder: %s\n", motivo); fflush(stdout); }
  if (ligada && !sim) { armar(0); nAmo = nPior = 0; }
  ligada = sim && pronta == 1;
}
void amostra_quadro(void) { if (ligada) { nAmo = 0; armar(1); } }
void amostra_parar(void) { if (ligada) armar(0); }
void amostra_guardar(void) { nPior = ligada ? nAmo : 0; memcpy(pior, amo, sizeof(Amo) * (size_t)nPior); }

typedef struct { uintptr_t e; int n; char lib[28]; } Conta;
static int contar(Conta *c, int n, int max, uintptr_t e, const char *lib) {
  for (int i = 0; i < n; i++) if (c[i].e == e && !strcmp(c[i].lib, lib)) { c[i].n++; return n; }
  if (n < max) { c[n].e = e; c[n].n = 1; snprintf(c[n].lib, sizeof c[n].lib, "%s", lib); n++; }
  return n;
}
static void ordenar(Conta *c, int n) {
  for (int i = 1; i < n; i++) { Conta x = c[i]; int j = i; for (; j > 0 && c[j - 1].n < x.n; j--) c[j] = c[j - 1]; c[j] = x; }
}
int amostra_texto(char *dst, size_t n) {
  static Conta onde[N_AMO], quem[N_AMO * N_CHA];
  int no = 0, nq = 0; size_t k;
  if (!nPior || n < 80) return 0;
  for (int i = 0; i < nPior; i++) {
    Dl_info d;
    const Amo *a = &pior[i];
    if (a->pc >= codIni && a->pc < codFim) no = contar(onde, no, N_AMO, a->pc - baseNossa, "app");
    else {   // another library: its name is enough to tell the graphics driver from the rest
      const char *b = dladdr((void *)a->pc, &d) && d.dli_fname ? strrchr(d.dli_fname, '/') : NULL;
      no = contar(onde, no, N_AMO, 0, b ? b + 1 : "?");
    }
    for (int j = 0; j < a->n; j++) {
      int rep = 0;
      for (int m = 0; m < j; m++) if (a->cha[m] == a->cha[j]) rep = 1;   // once per sample
      if (!rep) nq = contar(quem, nq, N_AMO * N_CHA, a->cha[j] - baseNossa, "");
    }
  }
  ordenar(onde, no); ordenar(quem, nq);
  k = (size_t)snprintf(dst, n, "amostra%d n=%d", (int)sizeof(void *) * 8, nPior);
  for (int i = 0; i < no && i < 10 && k + 48 < n; i++)
    k += (size_t)(onde[i].e ? snprintf(dst + k, n - k, " %s+%lx:%d", onde[i].lib, (unsigned long)onde[i].e, onde[i].n)
                            : snprintf(dst + k, n - k, " %s:%d", onde[i].lib, onde[i].n));
  k += (size_t)snprintf(dst + k, n - k, " |");
  for (int i = 0; i < nq && i < 26 && k + 24 < n; i++) k += (size_t)snprintf(dst + k, n - k, " %lx:%d", (unsigned long)quem[i].e, quem[i].n);
  nPior = 0;
  return (int)k;
}
#else
void amostra_ligar(int sim) { (void)sim; }
void amostra_quadro(void) { }
void amostra_parar(void) { }
void amostra_guardar(void) { }
int  amostra_texto(char *dst, size_t n) { (void)dst; (void)n; return 0; }
#endif
