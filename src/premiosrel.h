#ifndef PREMIOSREL_H
#define PREMIOSREL_H
#include <stddef.h>
// Nuvio Clean Legacy: award bands and watched marks on the details page's Recommendations (the
// owner, 20/12/2026). The recommendations are "tmdb:<id>" (TMDB) or "tt..." (Trakt).
// premiosrel_pedir with the row's ids (a new list starts one background job: awards from the skip
// server, then the IMDb ids of the "tmdb:" ones; a failed request is tried again after a minute
// when asked again). premiosrel_selo as premios_selo for one id; premiosrel_imdb gives the IMDb id
// for the watched mark (0 while not known).
void premiosrel_pedir(const char *const *ids, int n, int serie);
int  premiosrel_selo(const char *id, int serie, char *dst, size_t tam, int *venceu, int *outros);
int  premiosrel_imdb(const char *id, char *dst, size_t tam);
#endif
