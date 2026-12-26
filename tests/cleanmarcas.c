// Nuvio Clean Legacy: marks that couldn't be sent wait on the TV.
#include "../src/cleanmarcas.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct { char nome[64]; char *t; } A[64];
static int achar(const char *n) { int i; for (i = 0; i < 64; i++) if (A[i].t && !strcmp(A[i].nome, n)) return i; return -1; }
char *dados_ler(const char *n) { int i = achar(n); return i < 0 ? NULL : strdup(A[i].t); }
int dados_gravar(const char *n, const char *t) {
  int i = achar(n); if (i < 0) for (i = 0; A[i].t; i++) {}
  char *novo = strdup(t); free(A[i].t); A[i].t = novo; snprintf(A[i].nome, 64, "%s", n); return 1;
}
int dados_apagar(const char *n) { int i = achar(n); if (i < 0) return 0; free(A[i].t); A[i].t = NULL; return 1; }
static int st, vezes; static char ult[300], corpos[2000];
static int enviar(const char *u, const char *c, char **r) { (void)r; vezes++; snprintf(ult, sizeof ult, "%s", u); strcat(corpos, c); return st; }
int main(void) {
  int i;
  assert(cleanmarcas_n() == 0 && cleanmarcas_enviar("http://s/", enviar) == 0 && !vezes);
  assert(cleanmarcas_guardar("/api/contribute/tt1%3A2%3A3", "{\"a\":1}") && cleanmarcas_guardar("/api/contribute/tt2", "{\"b\":2}"));
  assert(!cleanmarcas_guardar("http://s/x", "{}") && !cleanmarcas_guardar("/x", ""));
  st = 0; assert(cleanmarcas_enviar("http://s/", enviar) == 0 && vezes == 1 && cleanmarcas_n() == 2);   // no connection: both stay
  assert(!strcmp(ult, "http://s/api/contribute/tt1%3A2%3A3"));
  st = 500; assert(cleanmarcas_enviar("http://s", enviar) == 0 && cleanmarcas_n() == 2);
  corpos[0] = 0; st = 201; assert(cleanmarcas_enviar("http://s", enviar) == 2 && cleanmarcas_n() == 0);
  assert(!strcmp(corpos, "{\"a\":1}{\"b\":2}") && !dados_ler("clean-marca-espera-0.txt"));           // in order, whole
  cleanmarcas_guardar("/api/contribute/tt3", "{}"); st = 400;
  assert(cleanmarcas_enviar("http://s", enviar) == 1 && cleanmarcas_n() == 0);                      // refused: dropped
  for (i = 0; i < CLEANMARCAS_MAX; i++) assert(cleanmarcas_guardar("/a", "{}"));
  assert(!cleanmarcas_guardar("/a", "{}"));
  st = 503; for (i = 0; i < CLEANMARCAS_TENTATIVAS; i++) cleanmarcas_enviar("http://s", enviar);
  assert(cleanmarcas_n() == CLEANMARCAS_MAX - 1);                                                   // not for ever
  puts("cleanmarcas: ok");
  return 0;
}
