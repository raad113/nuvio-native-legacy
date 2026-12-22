// The account's unchanged collections and row order are not applied again (owner's TV: 75-86 ms per cycle).
#include "../src/sync.c"
#include <assert.h>
static char *corpo(int pastas, const char *titulo) {
  char *s = malloc((size_t)pastas * 900 + 400), *w = s;
  w += sprintf(w, "[{\"collections_json\":[{\"id\":\"c1\",\"title\":\"G\",\"folders\":[");
  for (int i = 0; i < pastas; i++)
    w += sprintf(w, "%s{\"id\":\"p%d\",\"title\":\"%s %d\",\"catalogSources\":[{\"addonId\":\"a.b\",\"type\":\"movie\",\"catalogId\":\"k%d\"},{\"addonId\":\"a.b\",\"type\":\"series\",\"catalogId\":\"k%d\"}]}", i ? "," : "", i, titulo, i, i, i);
  sprintf(w, "]}]}]");
  return s;
}
static double aplicar(const char *col, const char *cat, int *mudou) {
  double t = syncRelogioMs();
  colBlob = strdup(col); temColBlob = 1;
  catHomeBlob = strdup(cat); temCatHomeBlob = 1;
  *mudou = aplicarEstruturaDaConta(0);
  assert(!colBlob && !catHomeBlob && !temColBlob && !temCatHomeBlob);
  return syncRelogioMs() - t;
}
int main(void) {
  char *a = corpo(243, "A"), *b = corpo(243, "B");
  const char *c1 = "[{\"settings_json\":{\"order\":[\"x\",\"y\"]}}]", *c2 = "[{\"settings_json\":{\"order\":[\"y\",\"x\"]}}]";
  int m; double t1, t2;
  t1 = aplicar(a, c1, &m); assert(m && col_n() >= 243);
  unsigned rc = col_revisao(), ro = catordem_revisao(), rf = fil_revisao();
  t2 = aplicar(a, c1, &m); assert(!m && rc == col_revisao() && ro == catordem_revisao() && rf == fil_revisao());
  aplicar(a, c2, &m); assert(m && catordem_revisao() != ro);           // order changed
  aplicar(b, c2, &m); assert(m && col_revisao() != rc);                // folders changed
  aplicar(b, c2, &m); assert(!m);
  col_esquecer_perfil(); assert(col_n() < 243);                        // forgotten here: the same answer applies again
  aplicar(b, c2, &m); assert(col_n() >= 243);
  printf("sync_estrutura_igual: ok (first %.1f ms, unchanged %.2f ms)\n", t1, t2);
  return 0;
}
