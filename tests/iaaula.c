// Nuvio Clean Legacy: teaching the AI, the C side's pure part.
#include "../src/iaaula.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static CleanItem it(const char *c, const char *s, long a, long b, int conf) {
  CleanItem x; memset(&x, 0, sizeof x); strcpy(x.categoria, c); strcpy(x.severidade, s); x.ini_ms = a; x.fim_ms = b; x.confirmada = conf; return x;
}
int main(void) {
  char d[400], u[200], *b;
  CleanItem v[6] = { it("sex", "low", 1000, 5000, 1), it("sex", "high", 9000, 12000, 1), it("nudity", "medium", 20000, 22000, 0),
                     it("violence", "high", 30000, 31000, 1), it("language", "low", 1, 2, 1), it("nudity", "low", 40000, 41000, 1) };
  v[4].audio = 1; v[5].disputada = 1;
  iaaula_sabidas(v, 6, 1, d, sizeof d);
  assert(!strcmp(d, "kissing,1000,5000;sex,9000,12000;-,20000,22000;-,30000,31000;-,40000,41000;"));
  iaaula_sabidas(v, 2, 0, d, sizeof d); assert(!strcmp(d, "-,1000,5000;-,9000,12000;"));   // not placed on this copy yet
  iaaula_sabidas(v, 2, 1, d, 25); assert(!strcmp(d, "kissing,1000,5000;"));                  // whole entries only
  b = iaaula_corpo("{\"bags\":[]}", "A \"b\"\\c.mkv");
  assert(b && !strcmp(b, "{\"copy\":{\"name\":\"A \\\"b\\\"\\\\c.mkv\",\"size\":0},\"bags\":[]}")); free(b);
  assert(!iaaula_corpo("", "x") && !iaaula_corpo(NULL, "x"));
  assert(iaaula_url(u, sizeof u, "http://s/", "tt12", 2, 3) && !strcmp(u, "http://s/api/teach/tt12%3A2%3A3"));
  assert(iaaula_url(u, sizeof u, "http://s", "tt12", 0, 0) && !strcmp(u, "http://s/api/teach/tt12"));
  assert(!iaaula_url(u, sizeof u, "", "tt12", 0, 0) && !iaaula_url(u, sizeof u, "http://s", "tt1/../x", 0, 0) && !iaaula_url(u, 12, "http://s", "tt12", 0, 0));
  puts("iaaula: ok");
  return 0;
}
