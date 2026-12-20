#ifndef PREMIOSREL_H
#define PREMIOSREL_H
#include <stddef.h>
// Nuvio Clean Legacy: award tags on the details page's Recommendations (the owner, 20/12/2026).
// The recommendations know only IMDb ids: the skip server answers by IMDb id
// (/api/awards/works?imdb=...). premiosrel_pedir with the row's ids (a new list starts one
// background request; a failed one is tried again after a minute when asked again);
// premiosrel_selo as premios_selo for one id.
void premiosrel_pedir(const char *const *imdbs, int n);
int  premiosrel_selo(const char *imdb, int serie, char *dst, size_t tam, int *venceu, int *outros);
#endif
