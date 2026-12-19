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
static const char *postResposta = "";   // the body the POST stand-in answers (marks read "status")
static int nListas;                      // skip list fetches (reload after a mark)
static int postStatus = 200;             // the POST stand-in's HTTP status
static int resposta = 200;
static const char *corpoResposta = "{\"skips\":[{\"startMs\":1000,\"endMs\":2000,\"channel\":\"both\"}],\"pending\":[]}";
static char ultimaUrl[1024];
static int atraso = 0;
// /api/refs/<id> answers (NULL = 404); slow refs keep a placement run busy
static const char *refId[4]; static char *refCorpo[4]; static int refsLentas = 0;
// stage 2b: OpenSubtitles list (NULL = 404) and the English subtitle body
static const char *listaOs; static char *ingCorpo; static int ingLento; static char listaUrl[1024];
static int buscar(const char *url, char **corpo, int *status) {
  if (strstr(url, "opensubtitles-v3.strem.io")) {
    snprintf(listaUrl, sizeof listaUrl, "%s", url);
    *status = listaOs ? 200 : 404; *corpo = listaOs ? strdup(listaOs) : NULL; return *status;
  }
  if (strstr(url, "subs.example")) {
    if (ingLento) usleep(400000);
    *status = ingCorpo ? 200 : 404; *corpo = ingCorpo ? strdup(ingCorpo) : NULL; return *status;
  }
  const char *r = strstr(url, "/api/refs/");
  if (r) {
    if (refsLentas) usleep(400000);
    for (int i = 0; i < 4; i++) if (refId[i] && !strcmp(r + 10, refId[i]) && refCorpo[i]) { *status = 200; *corpo = strdup(refCorpo[i]); return 200; }
    *status = 404; *corpo = NULL; return 404;
  }
  snprintf(ultimaUrl, sizeof ultimaUrl, "%s", url); nListas++;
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
  cleanstream_mudos_ligado(0);
  assert(cleanstream_quer_local() == 0);           // no fingerprint, no anchors, muting off
  cleanstream_mudos_ligado(1);
  assert(cleanstream_quer_local() == 1);           // stage 2b: muting wants this copy's lines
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

// --- stage 2b: English subtitle, dialogue, mutes ---
// The test reader: "ini|fim|text" per line
static int lerTeste(const char *b, long n, CleanFrase **out) {
  (void)n; int cap = 2048, k = 0; CleanFrase *v = malloc(sizeof *v * (size_t)cap);
  for (const char *p = b; *p; ) {
    char *e; long a = strtol(p, &e, 10); if (*e != '|') break;
    long z = strtol(e + 1, &e, 10); if (*e != '|') break;
    const char *t = e + 1, *nl = strchr(t, '\n'); size_t len = nl ? (size_t)(nl - t) : strlen(t);
    char *tx = malloc(len + 1); memcpy(tx, t, len); tx[len] = 0;
    if (k < cap) v[k++] = (CleanFrase){ a, z, tx }; else free(tx);
    p = nl ? nl + 1 : t + len;
  }
  *out = v; return k;
}
// English = film A; every 20th line has a swear word. Data copy = English - 5 s.
static char *ingles(int *nOut) {
  int n = filmeA(); char *j = malloc((size_t)n * 64 + 1); int k = 0;
  for (int i = 0; i < n; i++) k += sprintf(j + k, "%ld|%ld|%s\n", A[i].ini, A[i].fim, i % 20 == 7 ? "Damn this shit!" : "We need to go.");
  *nOut = n; return j;
}
static char *listaJson(void) { return strdup("{\"subtitles\":[{\"lang\":\"fre\",\"url\":\"https://subs.example/fr\"},{\"lang\":\"eng\",\"url\":\"https://subs.example/en\"}]}"); }
static int esperarMudos(int min) {
  CleanMudo m[64];
  for (int i = 0; i < 300; i++) { int k = cleanstream_mudos_legenda(m, 64); if (k >= min) return k; usleep(10000); }
  return cleanstream_mudos_legenda(m, 64);
}
static char *ancorado(long cena) {   // a skip without fingerprint at `cena` (data time) + anchors
  int n = filmeA(); char *j = malloc(60000); int k = sprintf(j, "{\"skips\":[{\"startMs\":%ld,\"endMs\":%ld}],\"pending\":[],\"anchors\":[", cena, cena + 4000);
  int prim = 1;
  for (int i = 7; i < n; i += 20) { k += sprintf(j + k, "%s{\"t\":%ld,\"text\":\"damn\"}", prim ? "" : ",", (A[i].ini + A[i].fim) / 2 - 5000); prim = 0; }
  sprintf(j + k, "]}");
  return j;
}
static void mudos_ingleses(void) {
  CleanItem v[8]; int e, n;
  char *lista = listaJson(); listaOs = lista; ingCorpo = ingles(&n);
  corpoResposta = "{\"skips\":[{\"startMs\":100000,\"endMs\":104000}],\"pending\":[]}"; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  cleanstream_ingles_pedir("tt0332452", 0, 0, "filename=x.mkv");
  enviarLocal(30000);
  int k = esperarMudos(20); assert(k >= 20);
  assert(strstr(listaUrl, "/subtitles/movie/tt0332452/filename=x.mkv.json"));
  CleanMudo m[64]; cleanstream_mudos_legenda(m, 64);
  // the first swear line is A[7]; on this copy it is 30 s later
  assert(m[0].ini_ms >= A[7].ini + 30000 - 1 && m[0].fim_ms <= A[7].fim + 30000 + 1);
  char rel[4096]; cleanstream_relato(rel, sizeof rel);
  assert(strstr(rel, "English subtitle (OpenSubtitles)") && !strstr(rel, "subs.example"));
  free(lista); free(ingCorpo); ingCorpo = NULL; listaOs = NULL;
}
static void cena_pelo_dialogo(void) {
  CleanItem v[8]; int e, n;
  char *lista = listaJson(), *pulos = ancorado(600000); listaOs = lista; ingCorpo = ingles(&n);
  corpoResposta = pulos; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e); cleanstream_duracao(9000000);
  cleanstream_ingles_pedir("tt0332452", 0, 0, "");
  enviarLocal(30000);
  for (int i = 0; i < 300; i++) { cleanstream_itens(v, 8, &e); if (v[0].ini_ms != 600000) break; usleep(10000); }
  long d = v[0].ini_ms - 600000; assert(d >= 35000 - 1500 && d <= 35000 + 1500);   // +5 s data->English, +30 s English->here
  char rel[4096]; cleanstream_relato(rel, sizeof rel); assert(strstr(rel, "by dialogue"));
  free(lista); free(pulos); free(ingCorpo); ingCorpo = NULL; listaOs = NULL;
}
static void ingles_titulo_velho(void) {
  CleanItem v[8]; int e, n;
  char *lista = listaJson(); listaOs = lista; ingCorpo = ingles(&n); ingLento = 1;
  resposta = 404;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  cleanstream_ingles_pedir("tt0332452", 0, 0, "");
  usleep(50000);
  cleanstream_pedir("tt0000777", 0, 0); esperar(v, 8, &e);
  enviarLocal(30000);
  usleep(900000);
  assert(cleanstream_mudos_legenda(NULL, 0) == 0 && esperarMudos(1) == 0);
  ingLento = 0; free(lista); free(ingCorpo); ingCorpo = NULL; listaOs = NULL; resposta = 200;
}
static void sem_falas_desta_copia(void) {
  CleanItem v[8]; int e, n;
  char *lista = listaJson(), *pulos = ancorado(600000); listaOs = lista; ingCorpo = ingles(&n);
  corpoResposta = pulos; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e); cleanstream_duracao(9000000);
  cleanstream_ingles_pedir("tt0332452", 0, 0, "");
  usleep(600000);
  assert(esperarMudos(1) == 0);
  cleanstream_itens(v, 8, &e); assert(v[0].ini_ms == 600000);
  free(lista); free(pulos); free(ingCorpo); ingCorpo = NULL; listaOs = NULL;
}
static void sem_lista_ainda_silencia(void) {
  CleanItem v[8]; int e, n;
  char *lista = listaJson(); listaOs = lista; ingCorpo = ingles(&n);
  resposta = 404;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  cleanstream_ingles_pedir("tt0332452", 0, 0, "");
  enviarLocal(0);
  assert(esperarMudos(20) >= 20);
  free(lista); free(ingCorpo); ingCorpo = NULL; listaOs = NULL; resposta = 200;
}

// --- shared AI scenes ---
static int nPosts; static char postUrl[512], postCorpo[512]; static int postLento;
static int enviarTeste(const char *url, const char *corpo, char **resp) {
  if (postLento) usleep(200000);
  nPosts++; snprintf(postUrl, sizeof postUrl, "%s", url); snprintf(postCorpo, sizeof postCorpo, "%s", corpo);
  if (resp) *resp = strdup(postResposta);
  return postStatus;
}
static const char *IA_JSON =
  "{\"skips\":[{\"startMs\":455374,\"endMs\":459374,\"refId\":\"8250fa053ad5fd8f\"}],\"pending\":[],"
  "\"aiScenes\":[{\"refId\":\"8250fa053ad5fd8f\",\"startMs\":600000,\"endMs\":610000,\"kind\":\"nudity\"},"
  "{\"refId\":\"8250fa053ad5fd8f\",\"startMs\":900000,\"endMs\":905000,\"kind\":\"kissing\"}]}";
static int itensIa(CleanItem *v, int max, int *n) {
  int e, k = cleanstream_itens(v, max, &e), m = 0;
  for (int i = 0; i < k; i++) m += v[i].ia;
  *n = k; return m;
}
static void ia_posicionadas(void) {
  CleanItem v[8]; int e, n;
  int nf = filmeA(); refId[0] = "8250fa053ad5fd8f"; free(refCorpo[0]); refCorpo[0] = refJson(A, nf);
  corpoResposta = IA_JSON; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  assert(itensIa(v, 8, &n) == 0);                       // not before a placement round
  cleanstream_duracao(9000000); enviarLocal(30000);
  int m = 0;
  for (int i = 0; i < 300 && (m = itensIa(v, 8, &n)) < 2; i++) usleep(10000);
  assert(m == 2);
  for (int i = 0; i < n; i++) if (v[i].ia) { long d = v[i].ini_ms - v[i].srv_ini; assert(d >= 29600 && d <= 30400); }
  char rel[4096]; cleanstream_relato(rel, sizeof rel); assert(strstr(rel, "Shared AI scenes: 2"));
}
static void ia_sem_lugar(void) {
  CleanItem v[8]; int e, n;
  const char *j = "{\"skips\":[],\"pending\":[],\"aiScenes\":[{\"refId\":\"0123456789abcdef\",\"startMs\":600000,\"endMs\":610000,\"kind\":\"sex\"}]}";
  refId[1] = "0123456789abcdef"; free(refCorpo[1]);
  refCorpo[1] = strdup("{\"durationMs\":9000000,\"cues\":[]}");   // too few lines: no fingerprint, but its length
  corpoResposta = j; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  cleanstream_duracao(9010000);                         // 10 s apart: left out
  usleep(500000); assert(itensIa(v, 8, &n) == 0);
  char rel[4096]; cleanstream_relato(rel, sizeof rel); assert(strstr(rel, "left out 1"));
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  cleanstream_duracao(9001000);                         // 1 s apart: kept as is
  int m = 0; for (int i = 0; i < 300 && !(m = itensIa(v, 8, &n)); i++) usleep(10000);
  assert(m == 1 && v[0].ini_ms == 600000);
  refId[1] = NULL;
}
static void ia_errada_uma_vez(void) {
  CleanItem v[8]; int e, n;
  ia_posicionadas();
  itensIa(v, 8, &n);
  int k = 0; while (!v[k].ia) k++;
  nPosts = 0;
  cleanstream_ia_errada(&v[k]); cleanstream_ia_errada(&v[k]);
  for (int i = 0; i < 100 && nPosts < 1; i++) usleep(10000);
  usleep(100000);
  assert(nPosts == 1);
  { const char *x = "/api/ai-scenes/tt0332452/wrong"; size_t lu = strlen(postUrl), lx = strlen(x); assert(lu > lx && !strcmp(postUrl + lu - lx, x)); }
  assert(strstr(postCorpo, "\"startMs\":600000") && strstr(postCorpo, "\"endMs\":610000") && strstr(postCorpo, "8250fa053ad5fd8f"));
}
static void ia_errada_titulo_novo(void) {
  CleanItem v[8]; int n;
  ia_posicionadas();
  itensIa(v, 8, &n);
  int k = 0; while (!v[k].ia) k++;
  nPosts = 0; postLento = 1;
  cleanstream_ia_errada(&v[k]);
  corpoResposta = "{\"skips\":[],\"pending\":[]}"; cleanstream_pedir("tt0000777", 0, 0);
  usleep(400000);
  assert(nPosts <= 1 && (!nPosts || strstr(postUrl, "tt0332452")));
  postLento = 0;
}

// Review: a list naming more refIds than one round can hold must not overflow
static void muitas_refs_ia(void) {
  CleanItem v[8]; int e;
  char *j = malloc(200000); int k = sprintf(j, "{\"skips\":[");
  for (int i = 0; i < 400; i++) k += sprintf(j + k, "%s{\"startMs\":%d,\"endMs\":%d,\"refId\":\"%016x\"}", i ? "," : "", 100000 + i * 10000, 104000 + i * 10000, 0x100000 + i);
  k += sprintf(j + k, "],\"pending\":[],\"aiScenes\":[");
  for (int i = 0; i < 200; i++) k += sprintf(j + k, "%s{\"refId\":\"%016x\",\"startMs\":%d,\"endMs\":%d,\"kind\":\"sex\"}", i ? "," : "", 0x900000 + i, 200000 + i * 9000, 203000 + i * 9000);
  sprintf(j + k, "]}");
  corpoResposta = j; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e); cleanstream_duracao(9000000);
  usleep(1500000);
  cleanstream_desligar(); usleep(200000);
  free(j);
}

// --- marks sent from the TV ---
static void marca_json(void) {
  static CleanFala f[60]; for (int i = 0; i < 60; i++) { f[i].ini = 1000 + i * 5000; f[i].fim = f[i].ini + 2000; }
  char b[8192];
  int k = clean_marca_json(b, sizeof b, 120000, 125000, "sex", "low", "both", "Kissing (marked on TV)", f, 60, "embedded", 7200000, "Movie.2160p.mkv");
  assert(k > 0 && strstr(b, "\"startMs\":120000") && strstr(b, "\"endMs\":125000") && strstr(b, "\"category\":\"sex\""));
  assert(strstr(b, "\"severity\":\"low\"") && strstr(b, "\"channel\":\"both\"") && strstr(b, "\"contributor\":\"nuvio-clean-legacy\""));
  assert(strstr(b, "\"ref\":{\"kind\":\"embedded\",\"durationMs\":7200000,\"cues\":[[1000,3000],") && strstr(b, "\"copy\":{\"name\":\"Movie.2160p.mkv\"}"));
  k = clean_marca_json(b, sizeof b, 1, 2000, "language", "medium", "audio", "x", f, 10, "subtitle-synced", 0, "");
  assert(k > 0 && !strstr(b, "\"ref\"") && !strstr(b, "\"copy\""));
  assert(clean_marca_json(b, 64, 120000, 125000, "sex", "low", "both", "x", f, 60, "embedded", 0, "") == -1);
}
static void marca_envia(void) {
  CleanItem v[8]; int e;
  corpoResposta = "{\"skips\":[],\"pending\":[]}"; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  enviarLocal(0);
  nPosts = 0; postResposta = "{\"status\":\"approved\"}"; int antes = nListas;
  cleanstream_marcar(120000, 125000, "sex", "low", "both", "Kissing (marked on TV)", "Movie.mkv");
  int r = 0; for (int i = 0; i < 200 && !r; i++) { r = cleanstream_marca_resultado(); if (!r) usleep(10000); }
  assert(r == 2 && cleanstream_marca_resultado() == 0);
  { const char *x = "/api/contribute/tt0332452"; size_t lu = strlen(postUrl), lx = strlen(x); assert(lu > lx && !strcmp(postUrl + lu - lx, x)); }
  assert(strstr(postCorpo, "\"ref\":{\"kind\":\"embedded\""));
  for (int i = 0; i < 100 && nListas == antes; i++) usleep(10000);
  assert(nListas > antes);
  assert(cleanstream_quer_local());   // this copy's lines were kept by the reload
  postResposta = "";
}
static void marca_titulo_novo(void) {
  CleanItem v[8]; int e;
  corpoResposta = "{\"skips\":[],\"pending\":[]}"; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  postLento = 1; postResposta = "{\"status\":\"pending\"}";
  cleanstream_marcar(120000, 125000, "nudity", "medium", "both", "Nudity (marked on TV)", "");
  cleanstream_pedir("tt0000777", 0, 0); esperar(v, 8, &e);
  int antes = nListas;
  usleep(500000);
  assert(cleanstream_marca_resultado() == 0 && nListas == antes);
  postLento = 0; postResposta = "";
}

// Review: after a non-IMDb title, a mark must not go to the previous film
static void marca_sem_titulo_valido(void) {
  CleanItem v[8]; int e;
  corpoResposta = "{\"skips\":[],\"pending\":[]}"; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  cleanstream_pedir("tmdb:12345", 0, 0);
  nPosts = 0; postResposta = "{\"status\":\"approved\"}";
  cleanstream_marcar(120000, 125000, "sex", "low", "both", "Kissing (marked on TV)", "");
  usleep(300000);
  assert(nPosts == 0 && cleanstream_marca_resultado() == -1);
  postResposta = "";
}

// Review: the server refusing a mark (400) is not an internet problem
static void marca_recusada(void) {
  CleanItem v[8]; int e;
  corpoResposta = "{\"skips\":[],\"pending\":[]}"; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  postStatus = 400; postResposta = "{\"error\":\"too long\"}";
  cleanstream_marcar(100000, 400000, "sex", "low", "both", "Kissing (marked on TV)", "");
  int r = 0; for (int i = 0; i < 200 && !r; i++) { r = cleanstream_marca_resultado(); if (!r) usleep(10000); }
  assert(r == -2);
  postStatus = 500;
  cleanstream_marcar(100000, 110000, "sex", "low", "both", "Kissing (marked on TV)", "");
  r = 0; for (int i = 0; i < 200 && !r; i++) { r = cleanstream_marca_resultado(); if (!r) usleep(10000); }
  assert(r == -1);
  postStatus = 200; postResposta = "";
}

// --- this TV's own AI scenes, shared as hints (POST /api/hints, source "ai") ---
static const CleanIaDica DICAS[3] = {
  { 100000, 110000, "nudity", 0.91f, 3 }, { 200000, 203000, "sex", 0.7f, 1 }, { 300000, 305000, "kissing", 0.8f, 4 } };
static void ia_dicas_json(void) {
  static CleanFala f[60]; for (int i = 0; i < 60; i++) { f[i].ini = 1000 + i * 5000; f[i].fim = f[i].ini + 2000; }
  char b[8192];
  int k = clean_ia_dicas_json(b, sizeof b, DICAS, 3, f, 60, "embedded", 7200000);
  assert(k > 0 && !strncmp(b, "{\"hints\":[", 10) && strstr(b, "\"source\":\"ai\""));
  assert(strstr(b, "{\"startMs\":100000,\"endMs\":110000,\"kind\":\"nudity\",\"notes\":[\"AI scene filter, score 0.91, 3 pictures\"]}"));
  assert(strstr(b, "\"kind\":\"kissing\""));
  assert(!strstr(b, "\"startMs\":200000,"));           // seen on one picture: stays on this TV
  assert(strstr(b, "\"ref\":{\"kind\":\"embedded\",\"durationMs\":7200000,\"cues\":[[1000,3000],"));
  assert(clean_ia_dicas_json(b, sizeof b, DICAS, 3, f, 10, "embedded", 0) == 0);   // no fingerprint: nothing to send
  assert(clean_ia_dicas_json(b, sizeof b, DICAS + 1, 1, f, 60, "embedded", 0) == 0); // nothing with 2+ pictures
  assert(clean_ia_dicas_json(b, 64, DICAS, 3, f, 60, "embedded", 0) == -1);
}
static void ia_dicas_envia(void) {
  CleanItem v[8]; int e;
  corpoResposta = "{\"skips\":[],\"pending\":[]}"; resposta = 200;
  cleanstream_pedir("tt0332452", 0, 0); esperar(v, 8, &e);
  enviarLocal(0);
  nPosts = 0; postStatus = 201;
  cleanstream_ia_dicas(DICAS, 3);
  for (int i = 0; i < 200 && !nPosts; i++) usleep(10000);
  assert(nPosts == 1);
  { const char *x = "/api/hints/tt0332452"; size_t lu = strlen(postUrl), lx = strlen(x); assert(lu > lx && !strcmp(postUrl + lu - lx, x)); }
  assert(!strncmp(postCorpo, "{\"hints\":[", 10));
  // A non-IMDb title: nothing goes to the previous film
  cleanstream_pedir("tmdb:12345", 0, 0);
  nPosts = 0; cleanstream_ia_dicas(DICAS, 3); usleep(200000);
  assert(nPosts == 0);
  postStatus = 200;
}

// The genuine-app pass goes only to the skip server, never to other sites (OpenSubtitles...)
static void prova_so_no_servidor(void) {
  char a[300], b[300];
  cleanstream_definir_prova("pass123", "dev-1");
  assert(cleanstream_cabecalhos("https://srv.example/api/skips/tt1", a, sizeof a, b, sizeof b) == 2);
  assert(!strcmp(a, "X-CleanStream-Device: dev-1") && !strcmp(b, "X-CleanStream-Token: pass123"));
  assert(cleanstream_cabecalhos("https://opensubtitles-v3.strem.io/subtitles/movie/tt1.json", a, sizeof a, b, sizeof b) == 0);
  assert(cleanstream_cabecalhos("https://srv.example.evil.com/api", a, sizeof a, b, sizeof b) == 0);
  // No pass yet: only the device id
  cleanstream_definir_prova("", "dev-1");
  assert(cleanstream_cabecalhos("https://srv.example/api/hints/tt1", a, sizeof a, b, sizeof b) == 1 && !strcmp(a, "X-CleanStream-Device: dev-1"));
  // A value with a line break is refused (no header injection)
  cleanstream_definir_prova("x\r\nEvil: 1", "dev-1");
  assert(cleanstream_cabecalhos("https://srv.example/api", a, sizeof a, b, sizeof b) == 1);
  cleanstream_definir_prova("", "");
}

// The editor key goes only to the skip server, and a key with odd characters is refused
static void editor_so_no_servidor(void) {
  char a[200];
  assert(!cleanstream_editor());
  assert(cleanstream_cabecalho_editor("https://srv.example/api/contribute/tt1", a, sizeof a) == 0 && !a[0]);
  cleanstream_definir_editor("ed_KEY-123");
  assert(cleanstream_editor());
  assert(cleanstream_cabecalho_editor("https://srv.example/api/contribute/tt1", a, sizeof a) == 1);
  assert(!strcmp(a, "X-CleanStream-Editor: ed_KEY-123"));
  assert(cleanstream_cabecalho_editor("https://srv.example.evil.com/api", a, sizeof a) == 0 && !a[0]);
  assert(cleanstream_cabecalho_editor("https://opensubtitles-v3.strem.io/x", a, sizeof a) == 0);
  cleanstream_definir_editor("x\r\nEvil: 1");
  assert(!cleanstream_editor());
  cleanstream_definir_editor("");
}

int main(void) {
  snprintf(dir, sizeof dir, "%s/nuvio-cleanstream-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
  assert(mkdtemp(dir));
  cleanstream_definir_buscador(buscar);
  cleanstream_definir_leitor(lerTeste);
  cleanstream_definir_envio(enviarTeste);
  cleanstream_definir_base("https://srv.example");
  cleanstream_definir_intervalo_ms(50);
  url(); carrega_salva_e_offline(); resposta_atrasada_descartada(); salvamentos_juntos(); ligado();
  refs_e_local(); local_titulo_velho(); ref_404(); aprendido_fica(); nova_copia(); muitas_impressoes(); relato_fica();
  mudos_ingleses(); cena_pelo_dialogo(); ingles_titulo_velho(); sem_falas_desta_copia(); sem_lista_ainda_silencia();
  ia_posicionadas(); ia_sem_lugar(); ia_errada_uma_vez(); ia_errada_titulo_novo(); muitas_refs_ia();
  marca_json(); marca_envia(); marca_titulo_novo(); marca_sem_titulo_valido(); marca_recusada();
  ia_dicas_json(); ia_dicas_envia(); prova_so_no_servidor(); editor_so_no_servidor();
  printf("ok: cleanstream (31 tests)\n");
  return 0;
}
