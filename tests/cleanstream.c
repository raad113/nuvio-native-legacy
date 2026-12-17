// Nuvio Clean Legacy: fetching and saving skip lists (src/cleanstream.c). A stand-in
// fetcher replaces the network; the data folder is a temporary directory.
//
//   bash tests/cleanstream.sh
#include "../src/cleanstream.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// --- data folder stand-in (the real one is dados.c) ---
static char dir[256];
int dados_gravar(const char *nome, const char *conteudo) {
  char c[512]; snprintf(c, sizeof c, "%s/%s", dir, nome);
  FILE *f = fopen(c, "w"); if (!f) return 0; fputs(conteudo, f); fclose(f); return 1;
}
char *dados_ler(const char *nome) {
  char c[512]; snprintf(c, sizeof c, "%s/%s", dir, nome);
  FILE *f = fopen(c, "r"); if (!f) return NULL;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  char *s = malloc((size_t)n + 1); size_t r = fread(s, 1, (size_t)n, f); s[r] = 0; fclose(f); return s;
}
int dados_apagar(const char *nome) { char c[512]; snprintf(c, sizeof c, "%s/%s", dir, nome); return unlink(c) == 0; }

// --- network stand-in ---
static int resposta = 200;
static const char *corpoResposta = "{\"skips\":[{\"startMs\":1000,\"endMs\":2000,\"channel\":\"both\"}],\"pending\":[]}";
static char ultimaUrl[1024];
static int atraso = 0;
static int buscar(const char *url, char **corpo, int *status) {
  snprintf(ultimaUrl, sizeof ultimaUrl, "%s", url);
  if (atraso) usleep(300000);
  *status = resposta; *corpo = resposta == 200 ? strdup(corpoResposta) : NULL;
  return resposta;
}

static int esperar(CleanItem *v, int max, int *estado) {
  int n = 0;
  for (int i = 0; i < 300; i++) {
    n = cleanstream_itens(v, max, estado);
    if (*estado != CLEAN_CARREGANDO) return n;
    usleep(10000);
  }
  return n;
}

static void url(void) {
  char u[512];
  assert(cleanstream_montar_url(u, sizeof u, "https://srv.example", "tt0111161", 0, 0));
  { const char *x = "https://srv.example/api/skips/tt0111161?pending=1&config="; assert(!strncmp(u, x, strlen(x))); }
  assert(strstr(u, "%22nudity%22%3A%22high%22") && strstr(u, "%22violence%22%3A%22medium%22") && strstr(u, "%22fear%22%3A%22off%22"));
  assert(cleanstream_montar_url(u, sizeof u, "https://srv.example/", "tt0944947", 1, 2));
  { const char *x = "https://srv.example/api/skips/tt0944947%3A1%3A2?pending=1&"; assert(!strncmp(u, x, strlen(x))); }
  assert(!cleanstream_montar_url(u, sizeof u, "https://srv.example", "kitsu:1", 0, 0));
  assert(!cleanstream_montar_url(u, sizeof u, "", "tt0111161", 0, 0));
}

static void carrega_salva_e_offline(void) {
  CleanItem v[8]; int e;
  resposta = 200;
  cleanstream_pedir("tt0111161", 0, 0);
  int n = esperar(v, 8, &e);
  assert(e == CLEAN_OK && n == 1 && v[0].ini_ms == 1000);
  // 404: the server knows nothing about it: no scenes
  resposta = 404;
  cleanstream_pedir("tt0000404", 0, 0);
  n = esperar(v, 8, &e);
  assert(e == CLEAN_OK && n == 0);
  // 500 after a saved answer: the saved list
  resposta = 500;
  cleanstream_pedir("tt0111161", 0, 0);
  n = esperar(v, 8, &e);
  assert(e == CLEAN_SALVO && n == 1);
  // 500 with nothing saved: failed (still retrying)
  cleanstream_pedir("tt0000500", 0, 0);
  n = esperar(v, 8, &e);
  assert(e == CLEAN_FALHOU && n == 0);
  // ...and a later retry that works
  resposta = 200;
  for (int i = 0; i < 100 && e != CLEAN_OK; i++) { usleep(20000); n = cleanstream_itens(v, 8, &e); }
  assert(e == CLEAN_OK && n == 1);
}

static void resposta_atrasada_descartada(void) {
  CleanItem v[8]; int e;
  resposta = 200; atraso = 1;
  cleanstream_pedir("tt0000001", 0, 0);
  atraso = 0; resposta = 404;
  cleanstream_pedir("tt0000002", 0, 0);
  int n = esperar(v, 8, &e);
  usleep(500000);   // the first answer arrives late
  n = cleanstream_itens(v, 8, &e);
  assert(e == CLEAN_OK && n == 0);
}

// Many titles in a row: answers save side by side; the index must stay one clean name a line
static void salvamentos_juntos(void) {
  CleanItem v[8]; int e; char id[16];
  resposta = 200; atraso = 0;
  for (int i = 0; i < 40; i++) { snprintf(id, sizeof id, "tt%07d", 100 + i); cleanstream_pedir(id, 0, 0); }
  esperar(v, 8, &e);
  usleep(800000);
  char *idx = dados_ler("cleanstream-salvos.txt");
  assert(idx);
  for (char *l = idx, *f; *l; l = f + 1) {
    f = strchr(l, '\n'); assert(f);
    assert(f - l == (long)strlen("cleanstream-0123456789abcdef.json"));
    for (char *m = f + 1, *g; *m; m = g + 1) { g = strchr(m, '\n'); assert(g); assert(g - m != f - l || strncmp(m, l, (size_t)(f - l))); }
  }
  free(idx);
}

static void ligado(void) {
  assert(cleanstream_ligado() == 1);
  cleanstream_definir_ligado(0);
  assert(cleanstream_ligado() == 0);
  cleanstream_definir_ligado(1);
  assert(cleanstream_ligado() == 1);
}

int main(void) {
  snprintf(dir, sizeof dir, "%s/nuvio-cleanstream-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
  assert(mkdtemp(dir));
  cleanstream_definir_buscador(buscar);
  cleanstream_definir_base("https://srv.example");
  cleanstream_definir_intervalo_ms(50);
  url(); carrega_salva_e_offline(); resposta_atrasada_descartada(); salvamentos_juntos(); ligado();
  printf("ok: cleanstream (5 tests)\n");
  return 0;
}
