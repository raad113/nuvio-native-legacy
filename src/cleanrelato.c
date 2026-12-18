// Ver cleanrelato.h.
#include "cleanrelato.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cleanrelato_url(char *dst, size_t n, const char *base) {
  if (!base || !base[0]) return 0;
  size_t lb = strlen(base);
  int k = snprintf(dst, n, "%.*s/api/reports", (int)(base[lb - 1] == '/' ? lb - 1 : lb), base);
  return k > 0 && (size_t)k < n;
}

// Escapa para JSON em `out` (cabe: 6x). Devolve o fim.
static char *esc(char *out, const char *s) {
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { *out++ = '\\'; *out++ = (char)c; }
    else if (c == '\n') { *out++ = '\\'; *out++ = 'n'; }
    else if (c == '\r') { *out++ = '\\'; *out++ = 'r'; }
    else if (c == '\t') { *out++ = '\\'; *out++ = 't'; }
    else if (c < 0x20) out += sprintf(out, "\\u%04x", c);
    else *out++ = (char)c;
  }
  *out = 0;
  return out;
}

// As linhas de medicao de quadro (centenas por sessao) ficam de fora: os 20 000 caracteres sao
// para as linhas que explicam (addons, fileiras, alinhamento). Devolve copia (malloc) e conta.
static int medicao(const char *l) {
  static const char *const P[] = { "[quadro]", "[quadro-des]", "[swap]", "FPS=", "[tex-trace]", "[t] ", NULL };
  for (int i = 0; P[i]; i++) if (!strncmp(l, P[i], strlen(P[i]))) return 1;
  return 0;
}
// Linhas-chave: addons, fileiras da Home, colecoes, cartazes e o Nuvio Clean. A Home as escreve
// no comeco da sessao, que o fim guardado perderia; vao inteiras numa secao propria (as ultimas
// CLEANRELATO_CHAVE bytes delas).
#define CLEANRELATO_CHAVE 8000
static int chave(const char *l) {
  static const char *const P[] = { "[desc]", "[addons]", "[home]", "[fileiras]", "[col]", "[colecao]",
                                   "[colecoes]", "[poster]", "[descoberta]", "[nuvioclean]", "[queda]", "[legsync]", "[legenda]", "[autosync]", "[legref]", "[fonte]", "[fontecache]", "[voltafonte]", "[fonteregra]", "[player]", NULL };
  for (int i = 0; P[i]; i++) if (!strncmp(l, P[i], strlen(P[i]))) return 1;
  return 0;
}
static char *semMedicoes(const char *t, int *fora, char *chaves, size_t nch) {
  size_t n = strlen(t), kc = 0; char *o = malloc(n + 1), *w = o;
  *fora = 0;
  if (nch) chaves[0] = 0;
  if (!o) return NULL;
  for (const char *l = t; *l; ) {
    const char *f = strchr(l, '\n'); size_t k = f ? (size_t)(f - l + 1) : strlen(l);
    if (medicao(l)) (*fora)++;
    else {
      memcpy(w, l, k); w += k;
      if (chave(l) && nch > 1 && k < nch - 1) {
        // cabe sempre a mais nova: as mais velhas saem pela frente
        while (kc + k >= nch - 1) { char *nl = strchr(chaves, '\n'); size_t tira = nl ? (size_t)(nl - chaves + 1) : kc; memmove(chaves, chaves + tira, kc - tira + 1); kc -= tira; }
        memcpy(chaves + kc, l, k); kc += k; chaves[kc] = 0;
        if (!f) { chaves[kc++] = '\n'; chaves[kc] = 0; }
      }
    }
    l += k;
  }
  *w = 0;
  return o;
}

char *cleanrelato_corpo(const char *kind, const char *versao, const char *plataforma,
                        const char *cabeca, const char *texto) {
  const char *k = kind && (!strcmp(kind, "crash") || !strcmp(kind, "sync")) ? kind : "error";
  char cab[4300 + CLEANRELATO_CHAVE + 64], nota[96] = "";
  char *chaves = malloc(CLEANRELATO_CHAVE);
  if (!chaves) return NULL;
  int kc = snprintf(cab, sizeof cab, "Nuvio Clean Legacy %s (%s)\n", versao ? versao : "?", plataforma ? plataforma : "?");
  if (cabeca && cabeca[0] && kc > 0)
    snprintf(cab + kc, sizeof cab - (size_t)kc, "%.4000s%s---\n", cabeca, cabeca[strlen(cabeca) - 1] == '\n' ? "" : "\n");
  if (!texto) texto = "";
  int fora = 0;
  char *limpo = semMedicoes(texto, &fora, chaves, CLEANRELATO_CHAVE);
  if (limpo) texto = limpo;
  if (fora && kc > 0) { size_t u = strlen(cab); snprintf(cab + u, sizeof cab - u, "(%d measurement lines left out)\n", fora); }
  if (chaves[0] && strlen(texto) > CLEANRELATO_MAX_TEXTO - strlen(cab) - 64) {
    size_t u = strlen(cab);
    snprintf(cab + u, sizeof cab - u, "Key lines (add-ons, rows, collections):\n%s---\n", chaves);
  }
  size_t n = strlen(texto), cabe = CLEANRELATO_MAX_TEXTO - strlen(cab) - 64;
  const char *ini = texto;
  if (n > cabe) {
    ini = texto + (n - cabe);
    while (*ini && ((unsigned char)*ini & 0xC0) == 0x80) ini++;   // nunca no meio de um caractere
    const char *nl = strchr(ini, '\n');                          // comeca numa linha inteira
    if (nl && nl - ini < 400) ini = nl + 1;
    snprintf(nota, sizeof nota, "(start of the log cut: last %zu of %zu bytes)\n", strlen(ini), n);
  }
  size_t total = strlen(cab) + strlen(nota) + strlen(ini);
  char *j = malloc(total * 6 + 64);
  if (!j) { free(limpo); free(chaves); return NULL; }
  char *p = j + sprintf(j, "{\"kind\":\"%s\",\"text\":\"", k);
  p = esc(p, cab); p = esc(p, nota); p = esc(p, ini);
  strcpy(p, "\"}");
  free(limpo); free(chaves);
  return j;
}
