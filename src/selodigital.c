// Nuvio Clean Legacy: release band on film posters (see selodigital.h).
#include "selodigital.h"
#include "js.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int selodigital_regra(const char *status, const char *data, const char *hoje, char *dst, size_t n) {
  static const char *const MES[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
  if (dst && n) dst[0] = 0;
  if (!status || !dst || !n) return SD_NADA;
  if (!strcmp(status, "cinema")) return SD_CINEMA;
  int tipo = SD_DATA;
  if (!strncmp(status, "r-", 2)) tipo = !strcmp(status, "r-cinema") ? SD_CINEMA_EM : !strcmp(status, "r-digital") ? SD_DATA : SD_ESTREIA;
  else if (strcmp(status, "upcoming")) return SD_NADA;
  if (!data || strlen(data) < 10) return SD_NADA;
  if (hoje && strlen(hoje) >= 10 && strncmp(data, hoje, 10) <= 0) return SD_NADA;   // the day came: out now
  int a = atoi(data), m = atoi(data + 5), d = atoi(data + 8);
  if (m < 1 || m > 12 || d < 1) return SD_NADA;
  if (hoje && strlen(hoje) >= 4 && atoi(hoje) != a) snprintf(dst, n, "%s %d, %d", MES[m - 1], d, a);
  else snprintf(dst, n, "%s %d", MES[m - 1], d);
  return tipo;
}

int selodigital_ler(const char *json, void (*fn)(const char *, const char *, const char *, void *), void *u) {
  int n = 0;
  if (!json || !fn) return -1;
  const char *p = json;
  while (*p && *p != '{') p++;
  if (!*p) return -1;
  p++;
  // Top level: "id": { ... "digital": { "status": "...", "date": "..." | null } ... }
  for (;;) {
    while (*p && *p != '"' && *p != '}') p++;
    if (*p != '"') break;
    const char *ki = p + 1, *kf = strchr(ki, '"');
    if (!kf) break;
    char id[40]; size_t lk = (size_t)(kf - ki); if (lk >= sizeof id) lk = sizeof id - 1;
    memcpy(id, ki, lk); id[lk] = 0;
    p = kf + 1;
    while (*p && *p != '{' && *p != 'n') p++;
    if (*p != '{') { if (*p) p++; continue; }
    const char *f = js_fim(p);
    if (!f) break;
    char st[16] = "", dt[16] = "";
    const char *dg = strstr(p, "\"digital\"");
    if (dg && dg < f) {
      const char *o = dg + 9;
      while (o < f && *o != '{' && *o != 'n') o++;
      if (o < f && *o == '{') {
        const char *of = js_fim(o);
        if (of) { js_texto(o, of, "status", st, sizeof st); js_texto(o, of, "date", dt, sizeof dt); }
      }
    }
    // Not out anywhere yet: "upcoming": { "kind": "release", "date": ..., "via": "cinema" } (the owner,
    // 21/12/2026: when it comes to cinemas). Kept as status "r-<via>" with that date.
    { const char *up = strstr(p, "\"upcoming\":");
      if (up && up < f) {
        const char *o = up + 11;
        while (o < f && *o != '{' && *o != 'n') o++;
        if (o < f && *o == '{') {
          const char *of = js_fim(o);
          char kind[16] = "", via[12] = "", d2[16] = "";
          if (of) { js_texto(o, of, "kind", kind, sizeof kind); js_texto(o, of, "via", via, sizeof via);
                    js_texto(o, of, "date", d2, sizeof d2); }
          if (!strcmp(kind, "release") && d2[0]) {
            snprintf(st, sizeof st, "r-%s", via[0] ? via : "cinema");
            snprintf(dt, sizeof dt, "%s", d2);
          } else if (!strcmp(kind, "premiere") && d2[0]) {   // a show whose first episode hasn't aired (25/12/2026)
            snprintf(st, sizeof st, "r-tv");
            snprintf(dt, sizeof dt, "%s", d2);
          }
        }
      } }
    fn(id, st, dt, u); n++;
    p = f;
  }
  return n;
}

#ifndef SELODIGITAL_TESTE
#include "cleanstream.h"
#include "rede.h"
#include <pthread.h>
#include <time.h>
#include <SDL2/SDL.h>

#define SD_MAX 1500
#define SD_PEDIDOS 40
typedef struct { char id[16]; char st[12]; char dt[12]; time_t ate; int pedido, serie; } SdItem;
static SdItem *tab; static int nTab;
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static int vivo;
// Indice por hash (a Home pergunta por dezenas de cartazes a cada quadro): 4096 baldes, sondagem linear
#define SD_BALDES 4096
static short balde[SD_BALDES];   // indice+1 em tab; 0 = vazio
static unsigned sdHash(const char *s) { unsigned h = 2166136261u; for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u; return h; }
static SdItem *achar(const char *id) {
  for (unsigned b = sdHash(id) % SD_BALDES, k = 0; k < SD_BALDES; k++, b = (b + 1) % SD_BALDES) {
    if (!balde[b]) return NULL;
    if (!strcmp(tab[balde[b] - 1].id, id)) return &tab[balde[b] - 1];
  }
  return NULL;
}
static SdItem *novo(const char *id) {
  if (nTab >= SD_MAX) {   // cheio (raro): comeca de novo, o que estiver na tela volta a ser pedido
    for (int i = 0; i < nTab; i++) if (tab[i].pedido == 2) return NULL;   // um pedido em curso escreve nela
    nTab = 0; memset(balde, 0, sizeof balde);
  }
  SdItem *s = &tab[nTab++];
  memset(s, 0, sizeof *s); snprintf(s->id, sizeof s->id, "%s", id);
  for (unsigned b = sdHash(id) % SD_BALDES;; b = (b + 1) % SD_BALDES) if (!balde[b]) { balde[b] = (short)nTab; break; }
  return s;
}
static void guardar(const char *id, const char *st, const char *dt, void *u) {
  (void)u;
  SdItem *s = achar(id);
  if (!s) return;
  snprintf(s->st, sizeof s->st, "%s", st && st[0] ? st : "unknown");
  snprintf(s->dt, sizeof s->dt, "%s", dt ? dt : "");
  s->ate = time(NULL) + 12 * 3600; s->pedido = 0;
}
static void *buscar(void *arg) {
  (void)arg;
  for (;;) {
    char ids[SD_PEDIDOS * 14 + 8], shows[SD_PEDIDOS * 14 + 8] = ""; size_t k = 0, ks = 0; int q = 0;
    pthread_mutex_lock(&trava);
    for (int i = 0; i < nTab && q < SD_PEDIDOS; i++)
      if (tab[i].pedido == 1) { k += (size_t)snprintf(ids + k, sizeof ids - k, "%s%s", q ? "," : "", tab[i].id);
        if (tab[i].serie) ks += (size_t)snprintf(shows + ks, sizeof shows - ks, "%s%s", ks ? "," : "", tab[i].id);
        tab[i].pedido = 2; q++; }
    if (!q) { vivo = 0; pthread_mutex_unlock(&trava); return NULL; }
    pthread_mutex_unlock(&trava);
    const char *b = cleanstream_base();
    char *corpo = NULL; int st = 0;
    if (b && b[0]) {
      size_t lb = strlen(b); while (lb && b[lb - 1] == '/') lb--;
      char url[1800]; snprintf(url, sizeof url, "%.*s/api/badges?ids=%s%s%s", (int)lb, b, ids, ks ? "&shows=" : "", shows);
      const char *cab[] = { "Accept: application/json", NULL };
      corpo = rede_baixar_st(url, 30, cab, &st);
      if (corpo && (st < 200 || st > 299)) { free(corpo); corpo = NULL; }
    }
    pthread_mutex_lock(&trava);
    if (corpo) selodigital_ler(corpo, guardar, NULL);
    // what did not come back: try again in 10 minutes
    for (int i = 0; i < nTab; i++) if (tab[i].pedido == 2) { tab[i].pedido = 0; tab[i].ate = time(NULL) + 600; snprintf(tab[i].st, sizeof tab[i].st, "unknown"); }
    pthread_mutex_unlock(&trava);
    free(corpo);
    if (!b || !b[0]) { pthread_mutex_lock(&trava); vivo = 0; pthread_mutex_unlock(&trava); return NULL; }
    SDL_Delay(300);   // a short pause: the next batch is the next screenful
  }
}

int selodigital_para(const char *imdb, int serie, char *dst, size_t n) {
  if (dst && n) dst[0] = 0;
  if (!imdb || strncmp(imdb, "tt", 2) || strlen(imdb) > 12) return SD_NADA;
  char st[12] = "", dt[12] = ""; int pedir = 0;
  pthread_mutex_lock(&trava);
  if (!tab) tab = calloc(SD_MAX, sizeof *tab);
  SdItem *s = tab ? achar(imdb) : NULL;
  if (!s && tab && (s = novo(imdb))) s->serie = serie;
  if (s) {
    if (s->pedido == 0 && s->ate <= time(NULL)) { s->pedido = 1; pedir = 1; }
    snprintf(st, sizeof st, "%s", s->st); snprintf(dt, sizeof dt, "%s", s->dt);
  }
  if (pedir && !vivo) {
    pthread_t t; vivo = 1;
    if (pthread_create(&t, NULL, buscar, NULL) == 0) pthread_detach(t); else vivo = 0;
  }
  pthread_mutex_unlock(&trava);
  if (!st[0]) return SD_NADA;
  static char hoje[16]; static time_t hojeEm;
  time_t agora = time(NULL);
  if (agora - hojeEm > 60) { struct tm tm; localtime_r(&agora, &tm); strftime(hoje, sizeof hoje, "%Y-%m-%d", &tm); hojeEm = agora; }
  return selodigital_regra(st, dt, hoje, dst, n);
}
#endif
