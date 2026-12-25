// bash tests/selodigital.sh
#include "selodigital.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char visto[8][3][24]; static int nv;
static void cb(const char *id, const char *st, const char *dt, void *u) {
  (void)u; snprintf(visto[nv][0], 24, "%s", id); snprintf(visto[nv][1], 24, "%s", st); snprintf(visto[nv][2], 24, "%s", dt); nv++;
}
int main(void) {
  char b[48];
  assert(selodigital_regra("upcoming", "2026-01-15", "2025-12-21", b, sizeof b) == SD_DATA && !strcmp(b, "Jan 15, 2026"));
  assert(selodigital_regra("upcoming", "2026-03-02", "2026-01-10", b, sizeof b) == SD_DATA && !strcmp(b, "Mar 2"));
  assert(selodigital_regra("cinema", "", "2026-01-10", b, sizeof b) == SD_CINEMA && !b[0]);
  assert(selodigital_regra("digital", "2025-06-03", "2026-01-10", b, sizeof b) == SD_NADA && !b[0]);
  assert(selodigital_regra("upcoming", "2026-01-10", "2026-01-10", b, sizeof b) == SD_NADA);   // today: out now
  assert(selodigital_regra("upcoming", "", "2026-01-10", b, sizeof b) == SD_NADA);
  assert(selodigital_regra("unknown", "", "2026-01-10", b, sizeof b) == SD_NADA);
  const char *j = "{\"tt1\":{\"imdbId\":\"tt1\",\"clean\":false,\"digital\":{\"status\":\"upcoming\",\"date\":\"2026-01-15\"},\"upcoming\":null},"
                  "\"tt2\":{\"digital\":{\"status\":\"cinema\",\"date\":null}},\"tt3\":{\"digital\":null,\"upcoming\":{\"kind\":\"x\"}}}";
  assert(selodigital_ler(j, cb, NULL) == 3);
  assert(!strcmp(visto[0][0], "tt1") && !strcmp(visto[0][1], "upcoming") && !strcmp(visto[0][2], "2026-01-15"));
  assert(!strcmp(visto[1][0], "tt2") && !strcmp(visto[1][1], "cinema") && !visto[1][2][0]);
  assert(!strcmp(visto[2][0], "tt3") && !visto[2][1][0]);
  assert(selodigital_ler("nope", cb, NULL) == -1);
  assert(selodigital_regra("r-cinema", "2026-02-06", "2026-01-10", b, sizeof b) == SD_CINEMA_EM && !strcmp(b, "Feb 6"));
  assert(selodigital_regra("r-digital", "2026-02-06", "2026-01-10", b, sizeof b) == SD_DATA);
  assert(selodigital_regra("r-disc", "2026-02-06", "2026-01-10", b, sizeof b) == SD_ESTREIA);
  assert(selodigital_regra("r-cinema", "2026-01-10", "2026-01-10", b, sizeof b) == SD_NADA);   // the day came
  nv = 0;
  const char *k = "{\"tt9\":{\"digital\":{\"status\":\"unknown\",\"date\":null},\"upcoming\":{\"kind\":\"release\",\"date\":\"2026-02-06\",\"via\":\"cinema\"}},"
                  "\"tt8\":{\"digital\":{\"status\":\"upcoming\",\"date\":\"2026-03-01\"},\"upcoming\":{\"kind\":\"digital\",\"date\":\"2026-03-01\"}}}";
  assert(selodigital_ler(k, cb, NULL) == 2);
  assert(!strcmp(visto[0][1], "r-cinema") && !strcmp(visto[0][2], "2026-02-06"));
  assert(!strcmp(visto[1][1], "upcoming") && !strcmp(visto[1][2], "2026-03-01"));
  nv = 0;   // shows: only the first episode's date counts
  assert(selodigital_ler("{\"tt7\":{\"digital\":null,\"upcoming\":{\"kind\":\"premiere\",\"date\":\"2026-02-06\"}},"
                         "\"tt6\":{\"digital\":null,\"upcoming\":{\"kind\":\"episode\",\"date\":\"2026-02-06\",\"label\":\"S2E5\"}}}", cb, NULL) == 2);
  assert(!strcmp(visto[0][1], "r-tv") && !strcmp(visto[0][2], "2026-02-06") && !visto[1][1][0]);
  assert(selodigital_regra("r-tv", "2026-02-06", "2026-01-10", b, sizeof b) == SD_ESTREIA);
  printf("ok: selodigital (6 tests)\n");
  return 0;
}
