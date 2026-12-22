// The Android cache size check must not run on every write (the owner's TV: 12 s stuck at start-up, 22/12/2026).
// 1500 files in the cache, then 192 small writes like the daily trend job.
#include "../src/androidcache.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void grava(const char *dir, const char *n, size_t bytes) {
  char a[320], b[300]; static char buf[65536];
  snprintf(b, sizeof b, "%s/%s", dir, n); snprintf(a, sizeof a, "%s.tmp", b);
  FILE *f = fopen(a, "w"); assert(f);
  while (bytes) { size_t k = bytes > sizeof buf ? sizeof buf : bytes; assert(fwrite(buf, 1, k, f) == k); bytes -= k; }
  assert(!fclose(f)); assert(!rename(a, b));
}
int main(void) {
  char d[] = "/tmp/cacheXXXXXX", n[80]; assert(mkdtemp(d));
  char s[100]; snprintf(s, sizeof s, "%s/extras", d); mkdir(s, 0755);
  setenv("NUVIO_CACHE", "", 1);   // filling: no check
  for (int i = 0; i < 1500; i++) { snprintf(n, sizeof n, "extras/a%d", i); grava(d, n, 100); }
  setenv("NUVIO_CACHE", d, 1);
  double t = ms();
  for (int i = 0; i < 192; i++) { snprintf(n, sizeof n, "t%d", i); grava(d, n, 600); }
  t = ms() - t;
  printf("192 writes: %.0f ms\n", t); fflush(stdout);
  assert(t < 150);
  // Over the limit: brought back under it shortly after, without waiting for it here.
  int mb = (int)(NV_ANDROID_CACHE_BYTES >> 20) + 24;
  for (int i = 0; i * 8 < mb; i++) { snprintf(n, sizeof n, "extras/g%d", i); grava(d, n, 8 << 20); }
  int ok = 0;
  for (int i = 0; i < 100 && !ok; i++) { usleep(100000); ok = nv_android_cache_size() <= NV_ANDROID_CACHE_BYTES; }
  assert(ok);
  nv_android_cache_clear(); puts("android_cache_ritmo: ok");
  char c[200]; snprintf(c, sizeof c, "rm -rf %s", d); return system(c);
}
