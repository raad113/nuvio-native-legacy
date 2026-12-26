// NUVIO CLEAN LEGACY: a IA na TV, lado C (ver iatv.h).
#include "iatv.h"
#include "js.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static int tipoValido(const char *k) { return !strcmp(k, "kissing") || !strcmp(k, "nudity") || !strcmp(k, "sex"); }

static int lerLista(const char *json, const char *chave, IaTvCena *v, int max, int completa) {
  int n = 0;
  const char *p = js_array(json, NULL, chave);
  while (p && n < max) {
    const char *f = js_fim(p);
    if (!f) break;
    IaTvCena c; memset(&c, 0, sizeof c);
    c.ini_ms = (long)js_num(p, f, "a", -1); c.fim_ms = (long)js_num(p, f, "b", -1);
    js_texto(p, f, "k", c.tipo, sizeof c.tipo);
    c.aberto = js_num(p, f, "o", 0) > 0;
    if (completa) { c.pico = (float)js_num(p, f, "m", 0); c.fotos = (int)js_num(p, f, "f", 0); }
    if (c.ini_ms >= 0 && c.fim_ms > c.ini_ms && tipoValido(c.tipo)) v[n++] = c;
    p = js_prox(f);
  }
  return n;
}

int iatv_ler(const char *json, IaTvEstado *e) {
  if (!e) return -1;
  memset(e, 0, sizeof *e);
  e->progresso = -1;
  const char *s = json;
  while (s && *s && isspace((unsigned char)*s)) s++;
  if (!s || *s != '{') return -1;
  e->estado = (int)js_num(json, NULL, "e", 0);
  e->progresso = (int)js_num(json, NULL, "p", -1);
  e->adiante_s = (int)js_num(json, NULL, "f", 0);
  e->nc = lerLista(json, "c", e->cobrir, IATV_COBRIR_MAX, 0);
  e->ns = lerLista(json, "s", e->cenas, IATV_CENAS_MAX, 1);
  js_texto(json, NULL, "r", e->relato, sizeof e->relato);
  return 0;
}

int iatv_itens(const IaTvEstado *e, CleanItem *out, int max) {
  int n = 0;
  for (int i = 0; e && i < e->nc && n < max; i++) {
    CleanItem c; memset(&c, 0, sizeof c);
    c.ini_ms = c.srv_ini = e->cobrir[i].ini_ms; c.fim_ms = c.srv_fim = e->cobrir[i].fim_ms;
    c.ia = 2; c.criancas = 1; c.aberto = e->cobrir[i].aberto;
    snprintf(c.categoria, sizeof c.categoria, "%s", e->cobrir[i].tipo);
    out[n++] = c;
  }
  return n;
}

int iatv_quando(long pos, long ini, long fim, int aberto, int *seg, float *frac) {
  int q = pos < ini ? IATV_ANTES : aberto ? IATV_AGORA_ABERTA : pos < fim ? IATV_AGORA : IATV_DEPOIS;
  long ms = q == IATV_ANTES ? ini - pos + 999 : q == IATV_AGORA ? fim - pos + 999 : q == IATV_DEPOIS ? pos - fim : 0;
  if (seg) *seg = (int)(ms / 1000);
  if (frac) *frac = q == IATV_DEPOIS ? 1.0f : q == IATV_AGORA && fim > ini ? (float)(pos - ini) / (float)(fim - ini) : 0.0f;
  return q;
}

int iatv_juntar(long (*t)[2], int n) {
  int m = 0;
  for (int i = 1; i < n; i++)
    for (int k = i; k > 0 && t[k][0] < t[k - 1][0]; k--) {
      long a = t[k][0], b = t[k][1];
      t[k][0] = t[k - 1][0]; t[k][1] = t[k - 1][1]; t[k - 1][0] = a; t[k - 1][1] = b;
    }
  for (int i = 0; i < n; i++) {
    if (m > 0 && t[i][0] <= t[m - 1][1]) { if (t[i][1] > t[m - 1][1]) t[m - 1][1] = t[i][1]; }
    else { t[m][0] = t[i][0]; t[m][1] = t[i][1]; m++; }
  }
  return m;
}

const char *iatv_linha_fmt(const IaTvEstado *e, int *num) {
  if (num) *num = 0;
  if (!e) return NULL;
  switch (e->estado) {
    case IATV_VENDO: if (num) *num = e->ns; return "IA: vendo · %d cenas achadas";
    case IATV_ADIANTE: if (num) *num = e->adiante_s; return "IA: lendo à frente · %d s à frente";
    case IATV_BAIXANDO: if (num) *num = e->progresso < 0 ? 0 : e->progresso; return "IA: baixando %d %%";
    case IATV_COMECANDO: return "IA: começando";
    case IATV_TROPECOU: return "IA: pausada neste filme (ele estava travando)";
    case IATV_SEM_IMAGEM: return "IA: indisponível nesta cópia (a imagem não pode ser lida)";
    case IATV_FECHOU: return "IA: desligada neste filme";
    case IATV_BAIXA_FALHOU: return "IA: a baixa falhou, nova tentativa no próximo filme";
    case IATV_NAO_RODA: return "IA: não roda nesta TV";
    default: return NULL;
  }
}

int iatv_dicas(const IaTvEstado *e, CleanIaDica *out, int max, unsigned *marca) {
  unsigned h = 2166136261u; int n = 0;
  for (int i = 0; e && i < e->ns && n < max; i++) {
    const IaTvCena *c = &e->cenas[i];
    if (c->fotos < 2) continue;   // vista numa imagem so: fica nesta TV
    CleanIaDica d; memset(&d, 0, sizeof d);
    d.ini = c->ini_ms; d.fim = c->fim_ms; d.pico = c->pico; d.fotos = c->fotos;
    snprintf(d.tipo, sizeof d.tipo, "%s", c->tipo);
    out[n++] = d;
    long vals[3] = { c->ini_ms, c->fim_ms, c->fotos };
    for (int k = 0; k < 3; k++) { h ^= (unsigned)vals[k]; h *= 16777619u; }
    for (const char *t = c->tipo; *t; t++) { h ^= (unsigned char)*t; h *= 16777619u; }
  }
  if (marca) *marca = h;
  return n;
}

int iatv_cache_mb(int ajuste_mb, int ia_ligada, int canal) {
  if (canal) return 0;
  if (ia_ligada && ajuste_mb < 512) return 512;
  return ajuste_mb;
}

#ifndef NV_ANDROID
void iatv_ligar(int ligar, const char *chave) { (void)ligar; (void)chave; }
int  iatv_estado_cru(char *dst, size_t n) { if (dst && n) dst[0] = 0; return 0; }
void iatv_nao_cena(long ini_ms) { (void)ini_ms; }
void iatv_prova_iniciar(const char *base) { (void)base; }
int  iatv_prova(char *p, size_t np, char *a, size_t na, char *e, size_t ne) {
  if (p && np) p[0] = 0;
  if (a && na) a[0] = 0;
  if (e && ne) e[0] = 0;
  return 0;
}
#endif
