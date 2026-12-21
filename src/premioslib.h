#ifndef PREMIOSLIB_H
#define PREMIOSLIB_H
#include <stddef.h>
// Nuvio Clean Legacy: awards for the posters of the Home's Library row, by IMDb id (the owner,
// 21/12/2026). Asking for a title it doesn't know yet starts one background job that asks the skip
// server (GET /api/awards/works?imdb=..., 40 at a time); until the answer comes it returns 0. A failed
// request is tried again a minute later. Same answer as premios_selo: the top award's short name
// ("Oscar"), won or nominated, and how many other awards. `tipo` is the item's "movie" / "series".
int premioslib_selo(const char *imdb, const char *tipo, char *dst, size_t tam, int *venceu, int *outros);
#endif
