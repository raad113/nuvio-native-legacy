// Ver colfixas.h.
#include "colfixas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int colfixa_ler_texto(const char *txt, ColFixa *v, int max) {
  int n = 0;
  if (!txt || !v) return 0;
  for (const char *l = txt; *l && n < max; ) {
    const char *fim = strchr(l, '\n'); size_t len = fim ? (size_t)(fim - l) : strlen(l);
    char lin[400]; if (len >= sizeof lin) len = sizeof lin - 1;
    memcpy(lin, l, len); lin[len] = 0;
    l = fim ? fim + 1 : l + strlen(l);
    if (!lin[0] || lin[0] == '#') continue;
    char *c[4]; int k = 0; c[k++] = lin;
    for (char *p = lin; *p && k < 4; p++) if (*p == '\t') { *p = 0; c[k++] = p + 1; }
    if (k < 4 || !c[0][0]) continue;
    ColFixa f; memset(&f, 0, sizeof f);
    snprintf(f.pasta, sizeof f.pasta, "%s", c[0]); f.fonte = atoi(c[1]);
    snprintf(f.tipo, sizeof f.tipo, "%s", c[2]); snprintf(f.titulo, sizeof f.titulo, "%s", c[3]);
    if (f.fonte < 0 || (strcmp(f.tipo, "movie") && strcmp(f.tipo, "series"))) continue;
    v[n++] = f;
  }
  return n;
}
int colfixa_texto(const ColFixa *v, int n, char *dst, size_t cap) {
  size_t k = 0;
  int w = snprintf(dst, cap, "# Listas de pasta como fileira na Home (Nuvio Clean Legacy)\n# pasta\\tfonte\\ttipo\\ttitulo\n");
  if (w < 0 || (size_t)w >= cap) return -1;
  k = (size_t)w;
  for (int i = 0; i < n; i++) {
    w = snprintf(dst + k, cap - k, "%s\t%d\t%s\t%s\n", v[i].pasta, v[i].fonte, v[i].tipo, v[i].titulo);
    if (w < 0 || (size_t)w >= cap - k) return -1;
    k += (size_t)w;
  }
  return (int)k;
}
void colfixa_id(const ColFixa *f, char *dst, size_t n) { snprintf(dst, n, "%s~%d", f->pasta, f->fonte); }
void colfixa_chave(const ColFixa *f, char *dst, size_t n) { snprintf(dst, n, "nvcolfix_%s_%s~%d", f->tipo, f->pasta, f->fonte); }
int colfixa_id_ler(const char *id, char *pasta, size_t n, int *fonte) {
  const char *t = id ? strrchr(id, '~') : NULL;
  if (!t || t == id || (size_t)(t - id) >= n) return 0;
  memcpy(pasta, id, (size_t)(t - id)); pasta[t - id] = 0;
  char *e; long v = strtol(t + 1, &e, 10);
  if (e == t + 1 || *e || v < 0 || v >= 1000) return 0;
  *fonte = (int)v;
  return 1;
}

#ifndef NV_COLFIXAS_PURO
#include "dados.h"
#include "perfis.h"
#include <pthread.h>
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static ColFixa fixas[COLFIXA_MAX]; static int nFixas, perfilLido = -999;
static ColSource fontes[COLFIXA_MAX]; static unsigned char temFonte[COLFIXA_MAX];

static void arquivo(char *nome, size_t n) {
  int p = perfis_ativo();
  if (p <= 0) snprintf(nome, n, "colfixas.txt"); else snprintf(nome, n, "colfixas-p%d.txt", p);
}
static void lerLocked(void) {
  int p = perfis_ativo();
  if (p == perfilLido) return;
  char nome[64]; arquivo(nome, sizeof nome);
  char *s = dados_ler(nome);
  nFixas = colfixa_ler_texto(s, fixas, COLFIXA_MAX);
  free(s);
  perfilLido = p;
  memset(temFonte, 0, sizeof temFonte);   // ate o proximo colfixa_sincronizar (fio principal)
}
int colfixa_n(void) { pthread_mutex_lock(&trava); lerLocked(); int n = nFixas; pthread_mutex_unlock(&trava); return n; }
int colfixa_item(int i, ColFixa *out) {
  pthread_mutex_lock(&trava); lerLocked();
  int ok = i >= 0 && i < nFixas; if (ok) *out = fixas[i];
  pthread_mutex_unlock(&trava);
  return ok;
}
int colfixa_tem(const char *pasta) {
  int tem = 0;
  pthread_mutex_lock(&trava); lerLocked();
  for (int i = 0; i < nFixas && !tem; i++) tem = !strcmp(fixas[i].pasta, pasta ? pasta : "");
  pthread_mutex_unlock(&trava);
  return tem;
}
static void sincronizarLocked(void) {
  for (int i = 0; i < nFixas; i++) {
    temFonte[i] = 0;
    for (int k = 0; k < col_n(); k++) {
      const ColFolder *f = col_folder(k);
      if (f && !strcmp(f->id, fixas[i].pasta) && fixas[i].fonte < f->nSources) {
        fontes[i] = f->sources[fixas[i].fonte]; temFonte[i] = 1; break;
      }
    }
  }
}
void colfixa_sincronizar(void) { pthread_mutex_lock(&trava); lerLocked(); sincronizarLocked(); pthread_mutex_unlock(&trava); }
int colfixa_fonte(const char *id, ColSource *out) {
  int ok = 0;
  pthread_mutex_lock(&trava); lerLocked();
  for (int i = 0; i < nFixas && !ok; i++) {
    char x[128]; colfixa_id(&fixas[i], x, sizeof x);
    if (!strcmp(x, id) && temFonte[i]) { *out = fontes[i]; ok = 1; }
  }
  pthread_mutex_unlock(&trava);
  return ok;
}
int colfixa_alternar(const ColFolder *f) {
  if (!f || !f->id[0] || f->nSources <= 0) return -1;
  int r;
  pthread_mutex_lock(&trava); lerLocked();
  int achou = 0, w = 0;
  for (int i = 0; i < nFixas; i++) { if (!strcmp(fixas[i].pasta, f->id)) { achou = 1; continue; } fixas[w++] = fixas[i]; }
  nFixas = w;
  if (achou) r = 0;
  else {
    for (int j = 0; j < f->nSources && nFixas < COLFIXA_MAX; j++) {
      const ColSource *s = &f->sources[j];
      ColFixa x; memset(&x, 0, sizeof x);
      snprintf(x.pasta, sizeof x.pasta, "%s", f->id); x.fonte = j;
      const char *tipo = s->prov[0] ? (!strcasecmp(s->midia, "TV") ? "series" : "movie")
                                    : (!strcmp(s->type, "series") || !strcmp(s->type, "tv") ? "series" : "movie");
      snprintf(x.tipo, sizeof x.tipo, "%s", tipo);
      if (f->nSources == 1 || !s->title[0]) snprintf(x.titulo, sizeof x.titulo, "%s", f->title);
      else snprintf(x.titulo, sizeof x.titulo, "%.40s · %.50s", f->title, s->title);
      for (char *p = x.titulo; *p; p++) if (*p == '\t' || *p == '\n') *p = ' ';
      fixas[nFixas++] = x;
    }
    r = 1;
  }
  char txt[COLFIXA_MAX * 260 + 128], nome[64];
  if (colfixa_texto(fixas, nFixas, txt, sizeof txt) >= 0) { arquivo(nome, sizeof nome); dados_gravar(nome, txt); }
  sincronizarLocked();
  pthread_mutex_unlock(&trava);
  return r;
}
#endif
