// Nuvio Clean Legacy: logs and crash reports go to the owner's skip server (POST /api/reports,
// the box the admin page and the nightly crash check read). src/cleanrelato.c.
//   bash tests/cleanrelato.sh
#include "../src/cleanrelato.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void url(void) {
  char u[256];
  assert(cleanrelato_url(u, sizeof u, "https://srv.example") && !strcmp(u, "https://srv.example/api/reports"));
  assert(cleanrelato_url(u, sizeof u, "https://srv.example/") && !strcmp(u, "https://srv.example/api/reports"));
  assert(!cleanrelato_url(u, sizeof u, ""));
}

static void corpo(void) {
  char *j = cleanrelato_corpo("crash", "3.0.16", "android", NULL, "line \"one\"\nline\ttwo\\");
  assert(j);
  { const char *x = "{\"kind\":\"crash\",\"text\":\"Nuvio Clean Legacy 3.0.16 (android)\\n"; assert(!strncmp(j, x, strlen(x))); }
  assert(strstr(j, "line \\\"one\\\"\\nline\\ttwo\\\\\"}"));
  free(j);
  // An unknown kind is sent as "error"
  j = cleanrelato_corpo("whatever", "3.0.16", "webos", NULL, "x");
  assert(strstr(j, "\"kind\":\"error\"")); free(j);
}

static void so_o_fim(void) {
  // A long log keeps its END (where the problem is), cut at a line start, within the server's limit
  size_t n = 200000; char *log = malloc(n + 1);
  for (size_t i = 0; i < n; i++) log[i] = (i % 50 == 49) ? '\n' : 'a' + (char)(i / 50 % 26);
  log[n] = 0;
  memcpy(log + n - 6, "FIM!\n", 5); log[n - 1] = 0;
  char *j = cleanrelato_corpo("error", "3.0.16", "android", NULL, log);
  assert(strlen(j) < CLEANRELATO_MAX_TEXTO * 11 / 10);   // JSON escaping adds a little
  assert(strstr(j, "FIM!"));
  assert(strstr(j, "(start of the log cut: last "));
  const char *t = strstr(j, "bytes)\\n") + 5;   // the text after the cut note starts at a whole line
  assert(t && (t[3] == (char)('a' + 0) || (t[3] >= 'a' && t[3] <= 'z')));
  free(j); free(log);
}

static void utf8(void) {
  // The cut never splits a multi-byte character
  size_t n = 60000; char *log = malloc(n + 1);
  for (size_t i = 0; i + 1 < n; i += 2) { log[i] = (char)0xC3; log[i + 1] = (char)0xA9; }   // é
  log[n] = 0;
  char *j = cleanrelato_corpo("error", "v", "p", NULL, log);
  const char *t = strstr(j, "bytes)\\n") + 8;
  assert((unsigned char)t[0] == 0xC3);
  free(j); free(log);
}

// The Nuvio Clean timing summary goes first and is never cut, however long the log
static void cabeca(void) {
  size_t n = 100000; char *log = malloc(n + 1);
  memset(log, 'x', n); log[n] = 0;
  char *j = cleanrelato_corpo("error", "v", "p", "Align: this copy embedded, 1 fingerprint(s)\n  scene 0:07:35 -> 0:08:05 (by fingerprint)\n", log);
  const char *a = strstr(j, "Align: this copy embedded"), *b = strstr(j, "(start of the log cut");
  assert(a && b && a < b && strstr(j, "by fingerprint"));
  assert(strlen(j) < CLEANRELATO_MAX_TEXTO * 11 / 10);
  free(j); free(log);
}

// The frame-time measurement lines (hundreds a session) are left out, so the 20 000 characters
// hold the lines that explain things (add-ons, rows, timing)
static void sem_medicoes(void) {
  const char *log = "[desc] arab cinemeta: 3 catalogos\n[quadro] pior=48.0ms\n[quadro-des] rects=216\n[swap] periodo=41\n"
                    "FPS=23.5 pior=129.0ms\n[tex-trace] decode x\n[t] 12 ms\n[home] 24 fileiras\n";
  char *j = cleanrelato_corpo("error", "v", "p", NULL, log);
  assert(strstr(j, "[desc] arab cinemeta") && strstr(j, "[home] 24 fileiras"));
  // the rest of the measurements stay out; the slow frame and the start-up step go to their own
  // section at the top (quadros_lentos), once each
  assert(!strstr(j, "[swap]") && !strstr(j, "FPS=") && !strstr(j, "[tex-trace]"));
  { const char *q = strstr(j, "[quadro] pior=48.0ms"); assert(q && !strstr(q + 1, "[quadro] pior=48.0ms")); }
  { const char *q = strstr(j, "[t] 12 ms"); assert(q && !strstr(q + 1, "[t] 12 ms")); }
  assert(strstr(j, "(7 measurement lines left out)") == NULL);   // counted below
  assert(strstr(j, "(6 measurement lines left out)"));
  free(j);
}

// The add-on, row and timing lines from the whole session are kept even when the log is long:
// Home writes them at the start, which the kept end would miss
static void linhas_chave(void) {
  size_t n = 150000; char *log = malloc(n + 200); size_t k = 0;
  k += (size_t)sprintf(log + k, "[desc] addon Arab Cinemeta: manifesto HTTP 403\n[addons] Arab Cinemeta off\n");
  while (k < n) k += (size_t)sprintf(log + k, "[player] filler line number %zu\n", k);
  char *j = cleanrelato_corpo("error", "v", "p", NULL, log);
  assert(strstr(j, "[desc] addon Arab Cinemeta: manifesto HTTP 403") && strstr(j, "[addons] Arab Cinemeta off"));
  { char ult[64]; snprintf(ult, sizeof ult, "[player] filler line number"); assert(strstr(j, ult)); }   // the recent ones too
  assert(strlen(j) < CLEANRELATO_MAX_TEXTO * 11 / 10);
  free(j); free(log);
}

static void anotacoes(void) {
  char b[2000], l[120];
  for (int i = 0; i < 60; i++) { snprintf(l, sizeof l, "[colcapa] linha %02d com algum texto para encher o espaco das notas", i); cleanrelato_anotar(l); }
  int k = cleanrelato_anotacoes(b, sizeof b);
  assert(k > 0 && k < 1500 && strstr(b, "linha 59") && !strstr(b, "linha 00") && b[k - 1] == '\n');
  assert(!strncmp(b, "[colcapa] linha", 15));   // starts at a whole line
}

// The owner's log (19/12/2026): the cast page's and the AI's lines were pushed out by the start of
// the session and by later catalog/Trakt lines. They keep a part of their own.
static void linhas_nuvio_clean(void) {
  size_t cap = 400000; char *t = malloc(cap); size_t k = 0;
  for (int i = 0; i < 300; i++) k += (size_t)snprintf(t + k, cap - k, "[desc] fileira %d: something long enough to fill the key lines %d\n", i, i);
  k += (size_t)snprintf(t + k, cap - k, "[pessoa] awards from Wikidata: 36, on 5 title(s) of this page\n");
  k += (size_t)snprintf(t + k, cap - k, "[ia] 2 scene(s): kissing 12:01-12:09 (0.81, 3)\n");
  for (int i = 0; i < 600; i++) k += (size_t)snprintf(t + k, cap - k, "[trakt] sync line %d with a lot of text after it to fill the tail\n", i);
  for (int i = 0; i < 300; i++) k += (size_t)snprintf(t + k, cap - k, "[home] row %d rebuilt with more text to push key lines out\n", i);
  char *c = cleanrelato_corpo("error", "3.0.55", "android", NULL, t);
  assert(c && strstr(c, "awards from Wikidata: 36") && strstr(c, "kissing 12:01-12:09"));
  free(c); free(t);
}

// The worst slow frames and the start-up steps stay in the sent log (measurement lines are left out)
static void quadros_lentos(void) {
  size_t cap = 300000; char *t = malloc(cap); size_t k = 0;
  k += (size_t)snprintf(t + k, cap - k, "[t] 120 home pronta\n");
  for (int i = 0; i < 100; i++) {
    k += (size_t)snprintf(t + k, cap - k, "[quadro] pior=%d.0ms | ev=1 tela=home\n", 34 + i);
    k += (size_t)snprintf(t + k, cap - k, "[quadro-des] rects=%d tela=home\n", i);
    k += (size_t)snprintf(t + k, cap - k, "[home] something between frames %d\n", i);
  }
  // the idle screen's own slow frames stay out; the graphics chip's lines are kept
  k += (size_t)snprintf(t + k, cap - k, "[quadro] pior=400.0ms | ev=1 tela=descanso trans=-\n");
  k += (size_t)snprintf(t + k, cap - k, "[gpu-modos] lento: fps=41.9 layout=0 tela=home\n");
  char *c = cleanrelato_corpo("error", "3.0.63", "android", NULL, t);
  assert(c && !strstr(c, "pior=400.0ms") && strstr(c, "Graphics chip:\\n[gpu-modos] lento: fps=41.9"));
  assert(c && strstr(c, "Slow frames (worst 16, in order)"));
  assert(strstr(c, "pior=133.0ms") && strstr(c, "rects=99 tela=home") && !strstr(c, "pior=34.0ms"));
  assert(strstr(c, "pior=118.0ms") && !strstr(c, "pior=117.0ms"));
  assert(strstr(c, "[t] 120 home pronta"));
  free(c); free(t);
}

// 26 Dec 2026: the AI's once-a-minute lines pushed out why it wasn't reading ahead
static void ia_de_minuto_em_minuto(void) {
  size_t cap = 400000; char *t = malloc(cap); size_t k = 0;
  k += (size_t)snprintf(t + k, cap - k, "[ia] state 3, 0 scene(s): reading ahead off: the reason\n");
  for (int i = 1; i <= 60; i++) {
    k += (size_t)snprintf(t + k, cap - k, "[ia] state 3, 0 scene(s): %d pictures (821 ms each), 19 black (not checked), brightened 1510, body check 110\n", i * 100);
    for (int j = 0; j < 40; j++) k += (size_t)snprintf(t + k, cap - k, "[rede] line %d with a lot of text after it to fill the log up\n", j);
  }
  k += (size_t)snprintf(t + k, cap - k, "[ia] off\n");
  char *c = cleanrelato_corpo("error", "3.1.29", "android", NULL, t);
  assert(c && strstr(c, "reading ahead off: the reason") && strstr(c, ": 6000 pictures"));
  assert(!strstr(c, ": 3000 pictures"));
  free(c); free(t);
}

// 30 Dec 2026: after a film the summary alone passed the limit and the whole 190 KB went: HTTP 413
static void depois_de_um_filme(void) {
  size_t cap = 700000; char *t = malloc(cap), cab[4001]; size_t k = 0;
  for (int i = 0; i < 1000; i++) {
    k += (size_t)snprintf(t + k, cap - k, "[quadro] pior=%d.0ms | ev=1 tela=home trans=- %0150d\n[quadro-des] rects=%d tela=home %0200d\n", 40 + i % 90, i, i, i);
    if (i % 3 == 0) k += (size_t)snprintf(t + k, cap - k, "[desc] fileira %d com um nome comprido para encher as linhas-chave\n[nuvioclean] line %d %060d\n[legsync] automatico: passo %d %060d\n", i, i, i, i, i);
  }
  k += (size_t)snprintf(t + k, cap - k, "[autosync] the last one: sparse_dialogue\nthe end of the log\n");
  memset(cab, 'x', 4000); for (int i = 79; i < 4000; i += 80) cab[i] = '\n';
  cab[4000] = 0;
  char *c = cleanrelato_corpo("error", "3.1.42", "android", cab, t);
  assert(c && strlen(c) < 24000);
  assert(strstr(c, "Subtitle sync lines:") && strstr(c, "the last one: sparse_dialogue") && strstr(c, "the end of the log"));
  assert(strstr(c, "Key lines") && strstr(c, "Nuvio Clean lines") && strstr(c, "Slow frames"));
  free(c); free(t);
}

int main(void) {
  depois_de_um_filme();
  ia_de_minuto_em_minuto();
  anotacoes();
  linhas_chave();
  sem_medicoes();
  cabeca();
  url(); corpo(); so_o_fim(); utf8(); linhas_nuvio_clean(); quadros_lentos();
  printf("ok: cleanrelato (12 tests)\n");
  return 0;
}
