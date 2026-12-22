// Fracos: os testes de trakt.c que nao ligam agenda.c, dados.c nem rede.c inteiros.
#include "agenda.h"
#include "dados.h"
#include "rede.h"
#define W __attribute__((weak))
W int agenda_seguinte(const char *i, int t, int e, int *pt, int *pe, long long *ms) { (void)i; (void)t; (void)e; (void)pt; (void)pe; (void)ms; return 0; }
W void agenda_seguir(const char *i) { (void)i; }
W int agenda_registro_em(const char *i, AgItem *d) { (void)i; (void)d; return 0; }
W int agenda_dias(const char *d) { (void)d; return AG_SEM_DATA; }
W char *dados_ler(const char *n) { (void)n; return 0; }
W int dados_gravar_leve(const char *n, const char *c) { (void)n; (void)c; return 1; }
W char *dados_caminho(char *d, unsigned t, const char *n) { (void)d; (void)t; (void)n; return 0; }
W int rede_pedir(const RedePedido *p, RedeResposta *r) { (void)p; r->erro = REDE_INDISPONIVEL; return 0; }
W void rede_resposta_limpar(RedeResposta *r) { (void)r; }
char *rede_baixar_st(const char *, int, const char *const *, int *) __attribute__((weak));
char *rede_baixar_com(const char *, int, const char *const *) __attribute__((weak));
W char *rede_baixar_st_retry(const char *u, int s, const char *const *c, int *st, int *re) {
  char *r = rede_baixar_st ? rede_baixar_st(u, s, c, st) : 0;
  if (re) *re = 0;
  if (!r && rede_baixar_com && (r = rede_baixar_com(u, s, c)) && st) *st = 200;   // testes so com o GET sem codigo
  return r;
}
