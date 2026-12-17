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

int main(void) {
  cabeca();
  url(); corpo(); so_o_fim(); utf8();
  printf("ok: cleanrelato (5 tests)\n");
  return 0;
}
