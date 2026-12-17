// Nuvio Clean Legacy: fetching and saving skip lists (src/cleanstream.c). A stand-in
// fetcher replaces the network; the data folder is a temporary directory.
//
//   bash tests/cleanstream.sh
#include "../src/cleanstream.h"
#include "../src/cleanalinhar.h"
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
// /api/refs/<id> answers (NULL = 404); slow refs keep a placement run busy
static const char *refId[4]; static char *refCorpo[4]; static int refsLentas = 0;
static int buscar(const char *url, char **corpo, int *status) {
  const char *r = strstr(url, "/api/refs/");
  if (r) {
    if (refsLentas) usleep(400000);
    for (int i = 0; i < 4; i++) if (refId[i] && !strcmp(r + 10, refId[i]) && refCorpo[i]) { *status = 200; *corpo = strdup(refCorpo[i]); return 200; }
    *status = 404; *corpo = NULL; return 404;
  }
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

// --- stage 2a: lining up ---
static CleanFala A[600], B[600];
static int filmeA(void) {   // 600 lines, 2-5 s gaps, from 30 s
  unsigned long x = 7; long t = 30000;
  for (int i = 0; i < 600; i++) { x = x * 6364136223846793005UL + 1; A[i].ini = t; A[i].fim = t + 1000 + (long)((x >> 33) % 3000); t = A[i].fim + 300 + (long)((x >> 40) % 5000); }
  return 600;
}
static char *refJson(const CleanFala *v, int n) {
  char *j = malloc((size_t)n * 32 + 64); int k = sprintf(j, "{\"durationMs\":0,\"cues\":[");
  for (int i = 0; i < n; i++) k += sprintf(j + k, "%s[%ld,%ld]", i ? "," : "", v[i].ini, v[i].fim);
  sprintf(j + k, "]}");
  return j;
}
static const char *TROIA =
  "{\"skips\":[{\"startMs\":455374,\"endMs\":459374,\"refId\":\"8250fa053ad5fd8f\"}],"
  "\"pending\":[{\"startMs\":508509,\"endMs\":512512},{\"startMs\":903159,\"endMs\":931048}]}";
static int esperarAlinhado(int antes) {
  for (int i = 0; i < 300; i++) { int m = 0, a = cleanstream_alinhado(&m); if (a > antes) return a; usleep(10000); }
  return -1;
}
static void enviarLocal(long d) {
  int n = filmeA();
  for (int i = 0; i < n; i++) { B[i].ini = A[i].ini + d; B[i].fim = A[i].fim + d; }
  cleanstream_local(B, n, "embedded");
}

static void refs_e_local(void) {
  CleanItem v[8]; int e;
  int n = filmeA(); refId[0] = "8250fa053ad5fd8f"; refCorpo[0] = refJson(A, n);
  corpoResposta = TROIA; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0);
  esperar(v, 8, &e);
  usleep(100000);
  assert(cleanstream_alinhado(NULL) == 0);             // #5: no run before this copy's length is known
  cleanstream_duracao(9000000);
  int a = esperarAlinhado(0); assert(a >= 1);        // a first run without this copy's times
  assert(cleanstream_quer_local() == 1);
  enviarLocal(30000);
  assert(esperarAlinhado(a) > a);
  int m = 0; cleanstream_alinhado(&m); assert(m >= 29600);
  int k = cleanstream_itens(v, 8, &e); assert(k == 3);
  for (int i = 0; i < 3; i++) assert(v[i].ini_ms >= 455374 + 29600 && (i || v[i].ini_ms <= 455374 + 30400));
  char rel[4096]; assert(cleanstream_relato(rel, sizeof rel) > 0);
  assert(strstr(rel, "borrowed") && strstr(rel, "fingerprint") && strstr(rel, "embedded"));
  assert(!strstr(rel, "srv.example"));
}

static void local_titulo_velho(void) {
  CleanItem v[8]; int e;
  corpoResposta = TROIA; resposta = 200; refsLentas = 1;
  cleanstream_pedir("tt0332452", 0, 0);
  esperar(v, 8, &e);
  enviarLocal(30000);
  corpoResposta = "{\"skips\":[{\"startMs\":100000,\"endMs\":104000}],\"pending\":[]}";
  cleanstream_pedir("tt0000777", 0, 0);
  refsLentas = 0;
  esperar(v, 8, &e);
  usleep(1200000);
  int k = cleanstream_itens(v, 8, &e);
  assert(k == 1 && v[0].ini_ms == 100000);
  assert(cleanstream_quer_local() == 0);
}

static void ref_404(void) {
  CleanItem v[8]; int e;
  corpoResposta = "{\"skips\":[{\"startMs\":455374,\"endMs\":459374,\"refId\":\"8250fa053ad5fd8f\"},"
                  "{\"startMs\":2000000,\"endMs\":2004000,\"refId\":\"00000000000000ff\"}],\"pending\":[]}";
  cleanstream_pedir("tt0000888", 0, 0);
  cleanstream_duracao(9000000);
  esperar(v, 8, &e);
  int a = esperarAlinhado(0);
  enviarLocal(30000);
  assert(esperarAlinhado(a) > a);
  int k = cleanstream_itens(v, 8, &e);
  assert(k == 2 && v[0].ini_ms > 480000 && v[1].ini_ms == 2000000);
}

static void aprendido_fica(void) {
  CleanItem v[8]; int e;
  dados_gravar("cleanstream-desloc.txt", "outra 500\nK1 -2000\n");
  corpoResposta = "{\"skips\":[{\"startMs\":100000,\"endMs\":104000,\"refId\":\"00000000000000ff\"}],"
                  "\"pending\":[{\"startMs\":400000,\"endMs\":404000}]}";
  cleanstream_pedir("tt0000999", 0, 0);
  cleanstream_copia("K1");
  cleanstream_duracao(7000000);                       // a run that lines nothing up
  esperar(v, 8, &e);
  esperarAlinhado(0);
  int k = cleanstream_itens(v, 8, &e);
  assert(k == 2 && v[0].ini_ms == 100000 && v[1].ini_ms == 398000);
  char *f = dados_ler("cleanstream-desloc.txt");
  assert(f && strstr(f, "K1 -2000") && strstr(f, "outra 500"));
  free(f);
  // A run that lines something up replaces it, newest first
  corpoResposta = TROIA;
  cleanstream_pedir("tt0332452", 0, 0);
  cleanstream_copia("K1");
  cleanstream_duracao(9000000);
  esperar(v, 8, &e);
  int a = esperarAlinhado(0);
  enviarLocal(30000);
  esperarAlinhado(a); usleep(100000);
  f = dados_ler("cleanstream-desloc.txt");
  assert(f && !strncmp(f, "K1 ", 3) && !strstr(f, "K1 -2000") && strstr(f, "outra 500"));
  free(f);
}

// #1/#2: a new copy (source switch) drops the old copy's line times, length and key
static void nova_copia(void) {
  CleanItem v[8]; int e;
  int n = filmeA(); refId[0] = "8250fa053ad5fd8f"; free(refCorpo[0]); refCorpo[0] = refJson(A, n);
  corpoResposta = TROIA;
  cleanstream_pedir("tt0332452", 0, 0);
  cleanstream_copia("C1"); cleanstream_duracao(9000000);
  esperar(v, 8, &e);
  int a = esperarAlinhado(0);
  enviarLocal(30000);
  a = esperarAlinhado(a);
  cleanstream_itens(v, 8, &e); assert(v[0].ini_ms > 480000);
  cleanstream_nova_copia("C2");
  cleanstream_duracao(9000000);
  a = esperarAlinhado(a);
  cleanstream_itens(v, 8, &e);
  assert(v[0].ini_ms == 455374);                       // the old copy's times no longer apply
}
// #3: more than 64 fingerprints in one app session still line up
static void muitas_impressoes(void) {
  CleanItem v[8]; int e; char id[17], corpo[256], t[16];
  int n = filmeA(); free(refCorpo[0]); refCorpo[0] = refJson(A, n);
  for (int i = 0; i < 70; i++) {
    snprintf(id, sizeof id, "%016x", 0x1000 + i);
    refId[0] = id;
    snprintf(corpo, sizeof corpo, "{\"skips\":[{\"startMs\":455374,\"endMs\":459374,\"refId\":\"%s\"}],\"pending\":[]}", id);
    corpoResposta = corpo;
    snprintf(t, sizeof t, "tt%07d", 2000 + i);
    cleanstream_pedir(t, 0, 0);
    cleanstream_duracao(9000000);
    esperar(v, 8, &e);
    int a = esperarAlinhado(0);
    enviarLocal(30000);
    assert(esperarAlinhado(a) > a);
    cleanstream_itens(v, 8, &e);
    if (v[0].ini_ms < 480000) { fprintf(stderr, "title %d not lined up\n", i); assert(0); }
  }
  refId[0] = "8250fa053ad5fd8f";
}

// The last timing summary survives leaving the film (Send log is pressed after stopping it)
static void relato_fica(void) {
  CleanItem v[8]; int e;
  int n = filmeA(); refId[0] = "8250fa053ad5fd8f"; free(refCorpo[0]); refCorpo[0] = refJson(A, n);
  corpoResposta = TROIA; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); cleanstream_duracao(9000000);
  esperar(v, 8, &e);
  int a = esperarAlinhado(0); enviarLocal(30000); esperarAlinhado(a);
  char rel[4096]; assert(cleanstream_relato(rel, sizeof rel) > 0 && strstr(rel, "fingerprint"));
  cleanstream_desligar();
  assert(cleanstream_relato(rel, sizeof rel) > 0 && strstr(rel, "fingerprint") && strstr(rel, "tt0332452"));
}

int main(void) {
  snprintf(dir, sizeof dir, "%s/nuvio-cleanstream-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
  assert(mkdtemp(dir));
  cleanstream_definir_buscador(buscar);
  cleanstream_definir_base("https://srv.example");
  cleanstream_definir_intervalo_ms(50);
  url(); carrega_salva_e_offline(); resposta_atrasada_descartada(); salvamentos_juntos(); ligado();
  refs_e_local(); local_titulo_velho(); ref_404(); aprendido_fica(); nova_copia(); muitas_impressoes(); relato_fica();
  printf("ok: cleanstream (12 tests)\n");
  return 0;
}
