// Nuvio Clean Legacy: default row order (see ordempadrao.h).
#include "ordempadrao.h"
#include <string.h>

// The owner's Home on 19 Dec 2026 (settings report from 3.0.59). Matched as
// the end of the key, because the add-on's own prefix ("community.") can
// differ between installs.
static const char *const ORDEM[] = {
  "cleanstream_movie_cleanstream-digital",
  "cleanstream_movie_cleanstream-discover",
  "cleanstream_series_cleanstream-discover",
  "cleanstream_movie_cleanstream-marked",
  "cleanstream_series_cleanstream-series",
  "cleanstream_movie_cleanstream-all",
  "cleanstream_movie_cleanstream-year",
  "cleanstream_movie_cleanstream-popular",
  "cleanstream_movie_cleanstream-recent",
  "cleanstream_movie_cleanstream-unconfirmed",
};
#define N_ORDEM ((int)(sizeof ORDEM / sizeof ORDEM[0]))

int ordem_padrao_posto(const char *chave) {
  size_t n, m;
  int i;
  if (!chave) return -1;
  n = strlen(chave);
  for (i = 0; i < N_ORDEM; i++) {
    m = strlen(ORDEM[i]);
    // Whole key, or the end of it right after a '.' or '_' (never inside a word).
    if (n == m && !strcmp(chave, ORDEM[i])) return i;
    if (n > m && !strcmp(chave + n - m, ORDEM[i]) &&
        (chave[n - m - 1] == '.' || chave[n - m - 1] == '_'))
      return i;
  }
  return -1;
}

void ordem_padrao_aplicar(const char *const *chaves, int *ordem, int n) {
  int i, j, a, b;
  if (!chaves || !ordem || n < 2) return;
  // Insertion sort over the ranked slots only: stable, n is small (<= a few hundred).
  for (i = 1; i < n; i++) {
    int pi = ordem_padrao_posto(chaves[ordem[i]]);
    if (pi < 0) continue;
    j = i;
    for (;;) {
      // the previous ranked slot before j
      a = j - 1;
      while (a >= 0 && ordem_padrao_posto(chaves[ordem[a]]) < 0) a--;
      if (a < 0) break;
      if (ordem_padrao_posto(chaves[ordem[a]]) <= pi) break;
      b = ordem[a]; ordem[a] = ordem[j]; ordem[j] = b;
      j = a;
    }
  }
}
