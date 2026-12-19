// bash tests/ordempadrao.sh
#include "ordempadrao.h"
#include <stdio.h>
#include <string.h>
static int falhas;
#define OK(c) do { if (!(c)) { printf("FALHOU %s:%d %s\n", __FILE__, __LINE__, #c); falhas++; } } while (0)

int main(void) {
  OK(ordem_padrao_posto("community.cleanstream_movie_cleanstream-digital") == 0);
  OK(ordem_padrao_posto("cleanstream_movie_cleanstream-unconfirmed") == 9);
  OK(ordem_padrao_posto("community.xcleanstream_movie_cleanstream-all") == -1);
  OK(ordem_padrao_posto("library") == -1);
  OK(ordem_padrao_posto(NULL) == -1);
  {
    const char *c[] = {
      "continue_watching",                                   // 0
      "community.cleanstream_movie_cleanstream-recent",      // 1 rank 8
      "other.addon_movie_top",                               // 2
      "community.cleanstream_movie_cleanstream-digital",     // 3 rank 0
      "collection_x",                                        // 4
      "community.cleanstream_series_cleanstream-discover",   // 5 rank 2
    };
    int o[] = {0, 1, 2, 3, 4, 5};
    ordem_padrao_aplicar(c, o, 6);
    // unranked rows keep their slots; ranked ones sorted inside 1, 3, 5
    OK(o[0] == 0 && o[2] == 2 && o[4] == 4);
    OK(o[1] == 3 && o[3] == 5 && o[5] == 1);
  }
  {
    const char *c[] = { "a", "b" };
    int o[] = {1, 0};
    ordem_padrao_aplicar(c, o, 2);
    OK(o[0] == 1 && o[1] == 0);
  }
  if (!falhas) printf("ordempadrao: tudo certo\n");
  return falhas != 0;
}
