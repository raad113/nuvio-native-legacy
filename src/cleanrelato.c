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

char *cleanrelato_corpo(const char *kind, const char *versao, const char *plataforma,
                        const char *cabeca, const char *texto) {
  const char *k = kind && (!strcmp(kind, "crash") || !strcmp(kind, "sync")) ? kind : "error";
  char cab[4300], nota[96] = "";
  int kc = snprintf(cab, sizeof cab, "Nuvio Clean Legacy %s (%s)\n", versao ? versao : "?", plataforma ? plataforma : "?");
  if (cabeca && cabeca[0] && kc > 0)
    snprintf(cab + kc, sizeof cab - (size_t)kc, "%.4000s%s---\n", cabeca, cabeca[strlen(cabeca) - 1] == '\n' ? "" : "\n");
  if (!texto) texto = "";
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
  if (!j) return NULL;
  char *p = j + sprintf(j, "{\"kind\":\"%s\",\"text\":\"", k);
  p = esc(p, cab); p = esc(p, nota); p = esc(p, ini);
  strcpy(p, "\"}");
  return j;
}
