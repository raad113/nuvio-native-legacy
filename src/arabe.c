// Nuvio Clean Legacy: Arabic films and shows in Arabic (see arabe.h).
#include "arabe.h"
#include "js.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ajustes_titulos_arabe(void);

int arabe_tem_letra(const char *s) {   // U+0600..U+06FF in UTF-8: D8..DB xx
  for (; s && *s; s++) if ((unsigned char)*s >= 0xD8 && (unsigned char)*s <= 0xDB) return 1;
  return 0;
}
// The Arabic name of a TMDB object: the localized one when it is in Arabic, else the original one.
static int nomeArabe(const char *p, const char *f, char *dst, size_t n) {
  static const char *const CH[4] = { "title", "name", "original_title", "original_name" };
  for (int i = 0; i < 4; i++) {
    char t[160] = "";
    if (js_texto_raiz_em(p, f, CH[i], t, sizeof t) && arabe_tem_letra(t)) { snprintf(dst, n, "%s", t); return 1; }
  }
  return 0;
}
int arabe_ler_find(const char *json, int serie, long *idT, char *tit, size_t nt, char *sin, size_t ns) {
  const char *p, *f;
  char l[8] = "";
  *idT = 0; tit[0] = sin[0] = 0;
  if (!json) return -1;
  p = js_array(json, NULL, serie ? "tv_results" : "movie_results");
  if (!p || *p != '{') return -1;
  f = js_fim(p);
  *idT = (long)js_num(p, f, "id", 0.0);
  js_texto_raiz_em(p, f, "original_language", l, sizeof l);
  if (*idT <= 0) return -1;
  if (strcmp(l, "ar")) return 0;
  nomeArabe(p, f, tit, nt);
  if (!js_texto_raiz_em(p, f, "overview", sin, ns) || !arabe_tem_letra(sin)) sin[0] = 0;
  return 1;
}
int arabe_titulo_tmdb(const char *p, const char *f, char *dst, size_t n) {
  char l[8] = "";
  if (!ajustes_titulos_arabe() || !js_texto_raiz_em(p, f, "original_language", l, sizeof l) || strcmp(l, "ar")) return 0;
  return nomeArabe(p, f, dst, n);
}

#include "rede.h"
#include "dados.h"
#include "descoberta.h"
#include <pthread.h>
#include <time.h>
#include <SDL2/SDL.h>

enum { AR_PEDIR = 0, AR_NAO, AR_SIM, AR_SEM };   // to ask / not Arabic / Arabic / TMDB doesn't know it
typedef struct { char id[28]; char st, serie, fila; time_t ate; char *tit, *sin, *logo, *gen; } ArItem;
#define AR_MAX 4000
#define AR_BALDES 8192
#define AR_DIA 86400
static ArItem *tab; static int nTab;
static short balde[AR_BALDES];
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static int vivo, sujo, lido;

static unsigned arHash(const char *s) { unsigned h = 2166136261u; for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u; return h; }
static ArItem *achar(const char *id) {
  if (!tab) return NULL;
  for (unsigned b = arHash(id) % AR_BALDES;; b = (b + 1) % AR_BALDES) {
    if (!balde[b]) return NULL;
    if (!strcmp(tab[balde[b] - 1].id, id)) return &tab[balde[b] - 1];
  }
}
static void indexar(int i) {
  for (unsigned b = arHash(tab[i].id) % AR_BALDES;; b = (b + 1) % AR_BALDES) if (!balde[b]) { balde[b] = (short)(i + 1); return; }
}
static ArItem *novo(const char *id, int serie) {
  if (!tab && !(tab = calloc(AR_MAX, sizeof *tab))) return NULL;
  if (nTab >= AR_MAX) {   // full: keep only the Arabic ones, the others are asked again when seen
    int w = 0;
    for (int i = 0; i < nTab; i++) if (tab[i].st == AR_SIM && w < AR_MAX / 2) tab[w++] = tab[i];
    memset(tab + w, 0, sizeof *tab * (size_t)(AR_MAX - w));
    memset(balde, 0, sizeof balde);
    for (nTab = 0; nTab < w; nTab++) indexar(nTab);
  }
  ArItem *a = &tab[nTab];
  memset(a, 0, sizeof *a);
  snprintf(a->id, sizeof a->id, "%s", id); a->serie = (char)serie;
  indexar(nTab++);
  return a;
}
// "tt123:1:2" -> "tt123"; "tmdb:55" -> "tmdb:movie:55" (a film and a show can share the number). 0 = not a TMDB/IMDb id.
static int chaveDe(const char *imdb, const char *tipo, char *k, size_t n, int *serie) {
  *serie = tipo && strcmp(tipo, "movie") != 0;
  if (!imdb || (tipo && (!strcmp(tipo, "tv") || !strcmp(tipo, "channel")))) return 0;
  if (!strncmp(imdb, "tt", 2) && imdb[2] >= '0' && imdb[2] <= '9') { snprintf(k, n, "%.*s", (int)strcspn(imdb, ":"), imdb); return strlen(imdb) < 40; }
  if (!strncmp(imdb, "tmdb:", 5) && atol(imdb + 5) > 0) { snprintf(k, n, "tmdb:%s:%ld", *serie ? "tv" : "movie", atol(imdb + 5)); return 1; }
  return 0;
}
static void trocar(char **d, const char *s) { free(*d); *d = s && s[0] ? strdup(s) : NULL; }
static void umaLinha(char *s) { for (; *s; s++) if (*s == '\t' || *s == '\n' || *s == '\r') *s = ' '; }

// One line per title: id, state, series, valid until, name, story, logo, genres (TAB between them).
static void lerDisco(void) {   // under the lock
  if (lido) return;
  lido = 1;
  char *t = dados_ler("arabe.txt"), *p = t;
  int ar = 0, semHist = 0;
  int velho = t && !strncmp(t, "ARABE1\n", 7);
  if (velho || (t && !strncmp(t, "ARABE2\n", 7))) for (p += 7; *p;) {
    char *fim = strchr(p, '\n'), *c[8] = {0};
    if (fim) *fim = 0;
    char *q = p; int k = 0;
    for (; k < 8 && q; k++) { c[k] = q; q = strchr(q, '\t'); if (q) *q++ = 0; }
    if (k == 8 && c[0][0] && strlen(c[0]) < 28 && nTab < AR_MAX - 500 && !achar(c[0])) {
      ArItem *a = novo(c[0], atoi(c[2]));
      if (a) { a->st = (char)atoi(c[1]); a->ate = (time_t)atoll(c[3]);
        if (velho && a->st == AR_SIM && !c[5][0]) a->ate = 0;   // 3.1.2 looked at one country only: ask again
        if (a->st == AR_SIM) { ar++; trocar(&a->tit, c[4]); trocar(&a->sin, c[5]); trocar(&a->logo, c[6]); trocar(&a->gen, c[7]); semHist += !c[5][0]; } }
    }
    if (!fim) break;
    p = fim + 1;
  }
  free(t);
  if (nTab) { printf("[arabe] from the TV: %d title(s) known, %d in Arabic (%d without an Arabic story on TMDB)\n", nTab, ar, semHist); fflush(stdout); }
}
static void gravarDisco(void) {
  pthread_mutex_lock(&trava);
  size_t cap = 16, o = 0;
  for (int i = 0; i < nTab; i++) cap += 64 + (tab[i].tit ? strlen(tab[i].tit) : 0) + (tab[i].sin ? strlen(tab[i].sin) : 0) +
                                       (tab[i].logo ? strlen(tab[i].logo) : 0) + (tab[i].gen ? strlen(tab[i].gen) : 0);
  char *s = sujo ? malloc(cap) : NULL;
  if (s) {
    o = (size_t)snprintf(s, cap, "ARABE2\n");
    for (int i = 0; i < nTab; i++) if (tab[i].st != AR_PEDIR)
      o += (size_t)snprintf(s + o, cap - o, "%s\t%d\t%d\t%lld\t%s\t%s\t%s\t%s\n", tab[i].id, tab[i].st, tab[i].serie, (long long)tab[i].ate,
             tab[i].tit ? tab[i].tit : "", tab[i].sin ? tab[i].sin : "", tab[i].logo ? tab[i].logo : "", tab[i].gen ? tab[i].gen : "");
    sujo = 0;
  }
  pthread_mutex_unlock(&trava);
  if (s) { dados_gravar("arabe.txt", s); free(s); }
}

// Asks TMDB for one title (network; no lock held; at most `prazo` s a request). 1 = it is Arabic.
static int resolver(const char *id, int serie, int prazo) {
  char url[512], tit[160] = "", sin[900] = "", logo[200] = "", gen[120] = "", *c;
  const char *chave = desc_chave_tmdb();
  long idT = 0;
  int r = -2;   // -2 = no answer
  if (chave && chave[0]) {
    if (!strncmp(id, "tmdb:", 5)) { idT = atol(strrchr(id, ':') + 1); r = 1; }
    else {
      snprintf(url, sizeof url, "https://api.themoviedb.org/3/find/%s?api_key=%s&external_source=imdb_id&language=ar", id, chave);
      c = rede_baixar(url, prazo);
      if (c) {
        r = arabe_ler_find(c, serie, &idT, tit, sizeof tit, sin, sizeof sin);
        if (r < 0 && !js_array(c, NULL, "movie_results") && !js_array(c, NULL, "tv_results") && !strstr(c, "_results")) r = -2;
      }
      free(c);
    }
    if (r == 1) {   // the full page in Arabic: genres, the Arabic logo, and the texts for a "tmdb:" title
      snprintf(url, sizeof url, "https://api.themoviedb.org/3/%s/%ld?api_key=%s&language=ar&append_to_response=images,translations&include_image_language=ar",
               serie ? "tv" : "movie", idT, chave);
      c = rede_baixar(url, prazo);
      if (!c) r = strncmp(id, "tmdb:", 5) ? 1 : -2;
      else {
        const char *f = c + strlen(c), *p;
        char l[8] = "", s2[900] = "";
        js_texto_raiz_em(c, f, "original_language", l, sizeof l);
        if (strcmp(l, "ar")) r = 0;
        else {
          if (!tit[0]) nomeArabe(c, f, tit, sizeof tit);
          if (!sin[0] && js_texto_raiz_em(c, f, "overview", s2, sizeof s2) && arabe_tem_letra(s2)) snprintf(sin, sizeof sin, "%s", s2);
          // TMDB keeps Arabic per country too (Egypt, the Emirates...): "ar" alone gives only one of them.
          const char *tr = strstr(c, "\"translations\"");
          tr = tr ? strchr(tr, '{') : NULL;
          for (p = tr && (!sin[0] || !tit[0]) ? js_array(tr, js_fim(tr), "translations") : NULL; p && *p == '{'; p = js_prox(js_fim(p))) {
            const char *pf = js_fim(p), *da = strstr(p, "\"data\"");
            char iso[8] = "";
            js_texto(p, pf, "iso_639_1", iso, sizeof iso);
            da = !strcmp(iso, "ar") && da && da < pf ? strchr(da, '{') : NULL;
            if (!da) continue;
            if (!tit[0]) nomeArabe(da, js_fim(da), tit, sizeof tit);
            if (!js_texto_raiz_em(da, js_fim(da), "overview", s2, sizeof s2) || !arabe_tem_letra(s2)) continue;
            if (strlen(s2) > strlen(sin)) snprintf(sin, sizeof sin, "%s", s2);   // the fullest one
          }
          int g = 0; size_t o = 0;
          for (p = js_array(c, f, "genres"); p && *p == '{' && g < 3; p = js_prox(js_fim(p))) {
            char nome[40] = "";
            js_texto(p, js_fim(p), "name", nome, sizeof nome);
            if (nome[0] && o + strlen(nome) + 8 < sizeof gen) { o += (size_t)snprintf(gen + o, sizeof gen - o, "%s%s", g ? "  \xc2\xb7  " : "", nome); g++; }
          }
          const char *im = strstr(c, "\"images\"");
          im = im ? strchr(im, '{') : NULL;
          for (p = im ? js_array(im, js_fim(im), "logos") : NULL; p && *p == '{' && !logo[0]; p = js_prox(js_fim(p))) {
            char iso[8] = "", fp[120] = "";
            js_texto(p, js_fim(p), "iso_639_1", iso, sizeof iso);
            js_texto(p, js_fim(p), "file_path", fp, sizeof fp);
            size_t k = strlen(fp);
            if (!strcmp(iso, "ar") && fp[0] == '/' && !(k > 4 && !strcmp(fp + k - 4, ".svg")))
              snprintf(logo, sizeof logo, "https://image.tmdb.org/t/p/w500%s", fp);
          }
        }
        free(c);
      }
    }
  }
  umaLinha(tit); umaLinha(sin); umaLinha(gen);
  time_t t = time(NULL);
  pthread_mutex_lock(&trava);
  ArItem *a = achar(id);
  if (a) {
    a->fila = 0;
    if (r == -2) a->ate = t + 900;   // no answer: what was known stays, again in 15 minutes
    else {
      a->st = r == 1 && tit[0] ? AR_SIM : r < 0 ? AR_SEM : AR_NAO;
      a->ate = t + (a->st == AR_SIM ? (sin[0] ? 14 : 3) : a->st == AR_SEM ? 3 : 120) * (time_t)AR_DIA;
      if (a->st == AR_SIM) { trocar(&a->tit, tit); trocar(&a->sin, sin); trocar(&a->logo, logo); trocar(&a->gen, gen); }
      sujo = 1;
    }
  }
  static int ditos;   // the first ones are named in the log, for the "why is this one not in Arabic" question
  if (a && r != -2 && ditos < 25 && (a->st == AR_SEM || (a->st == AR_SIM && !sin[0]))) {
    ditos++;
    printf("[arabe] %s: %s\n", id, a->st == AR_SEM ? "TMDB doesn't know it" : "no Arabic story on TMDB"); fflush(stdout);
  }
  int ar = a && a->st == AR_SIM && r == 1;
  pthread_mutex_unlock(&trava);
  return ar;
}

static void *fioArabe(void *u) {
  int feitos = 0, ar = 0, novosAr = 0;
  Uint32 ult = SDL_GetTicks();
  (void)u;
  SDL_Delay(4000);   // the Home's own requests first
  for (;;) {
    char id[28] = ""; int serie = 0, i;
    pthread_mutex_lock(&trava);
    for (i = 0; i < nTab; i++) if (tab[i].fila) { snprintf(id, sizeof id, "%s", tab[i].id); serie = tab[i].serie; break; }
    pthread_mutex_unlock(&trava);
    if (id[0] && ajustes_titulos_arabe()) {
      if (resolver(id, serie, 12)) { ar++; novosAr++; }
      feitos++;
    }
    int acabou = !id[0] || !ajustes_titulos_arabe();
    // The screen changes a few times, not once per title
    if (novosAr && (acabou || SDL_GetTicks() - ult > 6000)) { cat_arabe_reaplicar(); novosAr = 0; ult = SDL_GetTicks(); }
    if (acabou || feitos % 60 == 0) gravarDisco();
    if (acabou) {
      if (feitos) { printf("[arabe] %d title(s) asked, %d made in Arabic\n", feitos, ar); fflush(stdout); feitos = ar = 0; }
      pthread_mutex_lock(&trava);
      int resta = 0;
      if (ajustes_titulos_arabe()) for (i = 0; i < nTab; i++) resta |= tab[i].fila;
      else for (i = 0; i < nTab; i++) tab[i].fila = 0;
      if (!resta) { vivo = 0; pthread_mutex_unlock(&trava); return NULL; }
      pthread_mutex_unlock(&trava);
    }
    SDL_Delay(100);
  }
}

void arabe_pedir_lote(const CatItem *v, int n) {
  int ha = 0;
  if (!v || n < 1 || !ajustes_titulos_arabe()) return;
  const char *ch = desc_chave_tmdb();
  if (!ch || !ch[0]) return;
  time_t t = time(NULL);
  pthread_mutex_lock(&trava);
  lerDisco();
  for (int i = 0; i < n; i++) {
    char k[28]; int serie;
    if (!chaveDe(v[i].imdb, v[i].tipo, k, sizeof k, &serie)) continue;
    ArItem *a = achar(k);
    if (!a) a = novo(k, serie);
    if (a && !a->fila && a->ate <= t) { a->fila = 1; ha = 1; }
  }
  if (ha && !vivo) {
    pthread_t th; vivo = 1;
    if (pthread_create(&th, NULL, fioArabe, NULL) == 0) pthread_detach(th); else vivo = 0;
  }
  pthread_mutex_unlock(&trava);
}

void arabe_resolver(const char *imdb, const char *tipo) {
  char k[28]; int serie, pedir;
  if (!ajustes_titulos_arabe() || !chaveDe(imdb, tipo, k, sizeof k, &serie)) return;
  pthread_mutex_lock(&trava);
  lerDisco();
  ArItem *a = achar(k);
  if (!a) a = novo(k, serie);
  pedir = a && a->st == AR_PEDIR && (a->fila || a->ate <= time(NULL));
  pthread_mutex_unlock(&trava);
  if (pedir && resolver(k, serie, 4)) { gravarDisco(); cat_arabe_reaplicar(); }
}

// Under the lock: the Arabic entry of this title, or NULL.
static ArItem *doTitulo(const char *imdb, const char *tipo) {
  char k[28]; int serie;
  if (!chaveDe(imdb, tipo, k, sizeof k, &serie)) return NULL;
  lerDisco();
  ArItem *a = achar(k);
  return a && a->st == AR_SIM && a->tit ? a : NULL;
}
static int por(char *dst, size_t n, const char *v) {
  if (!strncmp(dst, v, n - 1) && strlen(dst) == (strlen(v) < n - 1 ? strlen(v) : n - 1)) return 0;
  snprintf(dst, n, "%s", v);
  return 1;
}
int arabe_aplicar(CatItem *c) {
  int m = 0;
  if (!c || !c->imdb[0] || !ajustes_titulos_arabe()) return 0;
  pthread_mutex_lock(&trava);
  ArItem *a = doTitulo(c->imdb, c->tipo);
  if (a) {
    m |= por(c->titulo, sizeof c->titulo, a->tit);
    if (a->sin) m |= por(c->sinopse, sizeof c->sinopse, a->sin);
    if (a->gen) {   // "Film · Drama": the first part is the kind and stays
      const char *s = strstr(c->genero, "  \xc2\xb7  ");
      char g[160]; int k = s ? (int)(s - c->genero) : (int)strlen(c->genero);
      if (k > 0 && k < 60) { snprintf(g, sizeof g, "%.*s  \xc2\xb7  %s", k, c->genero, a->gen); m |= por(c->genero, sizeof c->genero, g); }
    }
    m |= por(c->logo, sizeof c->logo, a->logo ? a->logo : "");
    c->logoIdioma[0] = c->logoIdiomaUrl[0] = 0;   // the logo says the same name: nothing written under it
  }
  pthread_mutex_unlock(&trava);
  return m;
}
const char *arabe_lingua(const char *imdb, const char *tipo, const char *normal) {
  if (!ajustes_titulos_arabe()) return normal;
  pthread_mutex_lock(&trava);
  int ar = doTitulo(imdb, tipo) != NULL;
  pthread_mutex_unlock(&trava);
  return ar ? "ar" : normal;
}
int arabe_logo(const CatItem *c) {
  if (!c || !ajustes_titulos_arabe()) return 0;
  pthread_mutex_lock(&trava);
  ArItem *a = doTitulo(c->imdb, c->tipo);
  int r = !a ? 0 : a->logo && !strcmp(a->logo, c->logo) ? 2 : 1;
  pthread_mutex_unlock(&trava);
  return r;
}
