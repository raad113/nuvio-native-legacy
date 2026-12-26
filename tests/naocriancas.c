// Nuvio Clean Legacy: the list of titles kids' profiles don't see.
#include "../src/naocriancas.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  int n;
  long *v = naocriancas_ler("{\"ids\":[\"tt10886166\",\"tt0000012\",\"tt5\",\"x\"],\"more\":[\"tt99\"]}", &n);
  assert(n == 3 && naocriancas_tem(v, n, "tt10886166") && naocriancas_tem(v, n, "tt5") && naocriancas_tem(v, n, "tt0000012"));
  assert(!naocriancas_tem(v, n, "tt99") && !naocriancas_tem(v, n, "tmdb:5") && !naocriancas_tem(v, n, "") && !naocriancas_tem(v, n, NULL));
  assert(naocriancas_tem(v, n, "tt5:1:2") && !naocriancas_tem(v, n, "tt55"));
  free(v);
  v = naocriancas_ler("{\"ids\":[]}", &n); assert(n == 0 && !naocriancas_tem(v, n, "tt5")); free(v);
  assert(!naocriancas_ler("<html>", &n) && n == -1);
  assert(!naocriancas_ler(NULL, &n) && n == -1);
  puts("naocriancas: ok");
  return 0;
}
