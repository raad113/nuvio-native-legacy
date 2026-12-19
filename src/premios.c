// NUVIO CLEAN LEGACY: premios e indicacoes do Wikidata (ver premios.h).
#include "premios.h"
#include "js.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

static int codificar(char *dst, size_t n, const char *q) {
  int k = snprintf(dst, n, "https://query.wikidata.org/sparql?format=json&query=");
  if (k < 0 || (size_t)k >= n) return 0;
  static const char hex[] = "0123456789ABCDEF";
  for (const unsigned char *s = (const unsigned char *)q; *s; s++) {
    if (isalnum(*s) || *s == '-' || *s == '_' || *s == '.' || *s == '~') {
      if ((size_t)k + 1 >= n) return 0;
      dst[k++] = (char)*s;
    } else {
      if ((size_t)k + 3 >= n) return 0;
      dst[k++] = '%'; dst[k++] = hex[*s >> 4]; dst[k++] = hex[*s & 15];
    }
  }
  dst[k] = 0;
  return k;
}

int premios_url_obras(char *dst, size_t n, const long *filmes, int nf, const long *series, int ns) {
  char vf[1200] = "", vs[1200] = ""; size_t kf = 0, ks = 0;
  for (int i = 0; filmes && i < nf; i++) if (filmes[i] > 0 && kf + 16 < sizeof vf) kf += (size_t)snprintf(vf + kf, sizeof vf - kf, "\"%ld\" ", filmes[i]);
  for (int i = 0; series && i < ns; i++) if (series[i] > 0 && ks + 16 < sizeof vs) ks += (size_t)snprintf(vs + ks, sizeof vs - ks, "\"%ld\" ", series[i]);
  if (!dst || n < 64 || (!kf && !ks)) return 0;
  char q[3200], quem[2600];
  if (kf && ks) snprintf(quem, sizeof quem, "{ VALUES ?tm { %s} ?w wdt:P4947 ?tm } UNION { VALUES ?tt { %s} ?w wdt:P4983 ?tt }", vf, vs);
  else if (kf) snprintf(quem, sizeof quem, "VALUES ?tm { %s} ?w wdt:P4947 ?tm .", vf);
  else snprintf(quem, sizeof quem, "VALUES ?tt { %s} ?w wdt:P4983 ?tt .", vs);
  snprintf(q, sizeof q,
    "SELECT ?awardLabel ?won ?tm ?tt WHERE { %s "
    "{ ?w p:P166 ?s . ?s ps:P166 ?award . BIND(1 AS ?won) } UNION "
    "{ ?w p:P1411 ?s . ?s ps:P1411 ?award . BIND(0 AS ?won) } "
    "SERVICE wikibase:label { bd:serviceParam wikibase:language \"en\" . } } LIMIT 2000", quem);
  return codificar(dst, n, q);
}

int premios_url(char *dst, size_t n, long id) {
  if (!dst || n < 64 || id <= 0) return 0;
  char q[1400];
  snprintf(q, sizeof q,
    "SELECT ?awardLabel ?won ?tm ?tt ?imdb (YEAR(?d) AS ?ano) WHERE { "
    "?p wdt:P4985 \"%ld\" . "
    "{ ?p p:P166 ?s . ?s ps:P166 ?award . BIND(1 AS ?won) } UNION "
    "{ ?p p:P1411 ?s . ?s ps:P1411 ?award . BIND(0 AS ?won) } "
    "OPTIONAL { ?s pq:P1686 ?w . OPTIONAL { ?w wdt:P4947 ?tm } OPTIONAL { ?w wdt:P4983 ?tt } OPTIONAL { ?w wdt:P345 ?imdb } } "
    "OPTIONAL { ?s pq:P585 ?d } "
    "SERVICE wikibase:label { bd:serviceParam wikibase:language \"en\" . } } LIMIT 400", id);
  return codificar(dst, n, q);
}

// O "value" do campo `chave` de uma linha de bindings ({"chave" : {"type":..,"value":".."}}).
// A resposta do Wikidata vem com espacos em volta dos dois-pontos.
static int valor(const char *p, const char *fim, const char *chave, char *dst, size_t n) {
  char alvo[40];
  snprintf(alvo, sizeof alvo, "\"%s\"", chave);
  size_t la = strlen(alvo);
  dst[0] = 0;
  for (const char *q = p; q + la <= fim; q++) {
    if (memcmp(q, alvo, la)) continue;
    const char *r = q + la;
    while (r < fim && isspace((unsigned char)*r)) r++;
    if (r >= fim || *r != ':') continue;
    r++;
    while (r < fim && isspace((unsigned char)*r)) r++;
    if (r >= fim || *r != '{') continue;
    const char *f = js_fim(r);
    return js_texto(r, f ? f : fim, "value", dst, n);
  }
  return 0;
}

int premios_ler(const char *json, Premio *out, int max) {
  if (!json || !out || max <= 0) return -1;
  const char *s = json; while (*s && isspace((unsigned char)*s)) s++;
  if (*s != '{') return -1;
  int n = 0;
  const char *p = js_array(json, NULL, "bindings");
  while (p && n < max) {
    const char *fim = js_fim(p);
    if (!fim) break;
    Premio x; memset(&x, 0, sizeof x);
    char v[32];
    if (valor(p, fim, "awardLabel", x.nome, sizeof x.nome) && x.nome[0] && strncmp(x.nome, "http", 4)) {
      valor(p, fim, "won", v, sizeof v); x.venceu = atoi(v) == 1;
      if (valor(p, fim, "tm", v, sizeof v)) x.tmdb_filme = atol(v);
      if (valor(p, fim, "tt", v, sizeof v)) x.tmdb_serie = atol(v);
      valor(p, fim, "imdb", x.imdb, sizeof x.imdb);
      if (valor(p, fim, "ano", v, sizeof v)) x.ano = atoi(v);
      int rep = 0;
      for (int i = 0; i < n && !rep; i++)
        rep = !strcmp(out[i].nome, x.nome) && out[i].venceu == x.venceu && out[i].tmdb_filme == x.tmdb_filme &&
              out[i].tmdb_serie == x.tmdb_serie && out[i].ano == x.ano && (!out[i].imdb[0] || !x.imdb[0] || !strcmp(out[i].imdb, x.imdb));
      if (!rep) out[n++] = x;
    }
    p = js_prox(fim);
  }
  return n;
}

static int tem(const char *s, const char *sub) {
  size_t ls = strlen(sub);
  for (; *s; s++) if (!strncasecmp(s, sub, ls)) return 1;
  return 0;
}

void premios_curto(const char *r, char *dst, size_t n) {
  static const struct { const char *tem, *nome; } MAPA[] = {
    { "Academy Award", "Oscar" }, { "Golden Globe", "Golden Globe" }, { "BAFTA", "BAFTA" },
    { "British Academy", "BAFTA" }, { "Emmy", "Emmy" }, { "Screen Actors Guild", "SAG Award" },
    { "Golden Raspberry", "Razzie (worst)" }, { "Critics' Choice", "Critics' Choice" }, { "Saturn Award", "Saturn Award" },
    { "Palme d'Or", "Palme d'Or" }, { "Cannes", "Cannes" }, { "Golden Lion", "Venice" }, { "Venice", "Venice" },
    { "Golden Bear", "Berlinale" }, { "Berlin", "Berlinale" }, { "MTV Movie", "MTV Award" },
    { "People's Choice", "People's Choice" }, { "Grammy", "Grammy" }, { "Independent Spirit", "Spirit Award" },
  };
  if (!dst || !n) return;
  for (size_t i = 0; i < sizeof MAPA / sizeof MAPA[0]; i++)
    if (tem(r, MAPA[i].tem)) { snprintf(dst, n, "%s", MAPA[i].nome); return; }
  // Os outros: o nome ate " for " ("David di Donatello for Best Foreign Actor")
  const char *f = strstr(r, " for ");
  int l = f ? (int)(f - r) : (int)strlen(r);
  if (l > 28) l = 28;
  snprintf(dst, n, "%.*s", l, r);
}

static int casa(const Premio *p, long tmdb, const char *tipo, const char *imdb) {
  int serie = tipo && !strcmp(tipo, "tv");
  if (tmdb > 0 && (serie ? p->tmdb_serie : p->tmdb_filme) == tmdb) return 1;
  return imdb && imdb[0] && p->imdb[0] && !strcmp(imdb, p->imdb);
}

int premios_linha(const Premio *v, int n, long tmdb, const char *tipo, const char *imdb,
                  char *dst, size_t tam, const char *txtV, const char *txtI) {
  char venc[6][24], ind[6][24]; int nv = 0, ni = 0;
  if (!dst || !tam) return 0;
  dst[0] = 0;
  for (int pass = 1; pass >= 0; pass--)   // recebidos primeiro: um premio recebido nao aparece de novo como indicacao
    for (int i = 0; i < n; i++) {
      if (v[i].venceu != pass || !casa(&v[i], tmdb, tipo, imdb)) continue;
      char c[24]; premios_curto(v[i].nome, c, sizeof c);
      int ja = 0;
      for (int k = 0; k < nv && !ja; k++) ja = !strcmp(venc[k], c);
      for (int k = 0; k < ni && !ja; k++) ja = !strcmp(ind[k], c);
      if (ja) continue;
      if (pass && nv < 6) snprintf(venc[nv++], 24, "%s", c);
      else if (!pass && ni < 6) snprintf(ind[ni++], 24, "%s", c);
    }
  if (!nv && !ni) return 0;
  size_t k = 0;
  for (int g = 0; g < 2; g++) {
    int cnt = g ? ni : nv; char (*lst)[24] = g ? ind : venc;
    if (!cnt) continue;
    k += (size_t)snprintf(dst + k, tam - k, "%s%s: ", k ? " \xc2\xb7 " : "", g ? txtI : txtV);
    for (int i = 0; i < cnt && k < tam; i++) k += (size_t)snprintf(dst + k, tam - k, "%s%s", i ? ", " : "", lst[i]);
    if (k >= tam) { dst[tam - 1] = 0; return 1; }
  }
  return 1;
}

int premios_selo(const Premio *v, int n, long tmdb, const char *tipo, const char *imdb,
                 char *dst, size_t tam, int *venceu, int *outros) {
  static const char *const ORDEM[] = { "Oscar", "Golden Globe", "BAFTA", "Emmy", "Palme d'Or", "Venice",
                                       "Berlinale", "SAG Award", "Critics' Choice" };
  const int NO = (int)(sizeof ORDEM / sizeof ORDEM[0]);
  int melhor = -1, nota = 1 << 30;
  if (dst && tam) dst[0] = 0;
  for (int i = 0; i < n; i++) {
    if (!casa(&v[i], tmdb, tipo, imdb) || tem(v[i].nome, "Golden Raspberry")) continue;
    char c[24]; premios_curto(v[i].nome, c, sizeof c);
    int k = NO;
    for (int j = 0; j < NO; j++) if (!strcmp(c, ORDEM[j])) { k = j; break; }
    int s = k * 2 + (v[i].venceu ? 0 : 1);   // menor = mais importante
    if (s < nota) { nota = s; melhor = i; }
  }
  if (outros) *outros = 0;
  if (melhor < 0) return 0;
  char top[24]; premios_curto(v[melhor].nome, top, sizeof top);
  if (dst && tam) snprintf(dst, tam, "%s", top);
  if (venceu) *venceu = v[melhor].venceu;
  if (outros) {   // other different award names (short form), Razzies left out
    char vistos[24][24]; int nv = 0;
    for (int i = 0; i < n; i++) {
      if (!casa(&v[i], tmdb, tipo, imdb) || tem(v[i].nome, "Golden Raspberry")) continue;
      char c[24]; premios_curto(v[i].nome, c, sizeof c);
      int ja = !strcmp(c, top);
      for (int k = 0; k < nv && !ja; k++) ja = !strcmp(vistos[k], c);
      if (!ja && nv < 24) snprintf(vistos[nv++], 24, "%s", c);
    }
    *outros = nv;
  }
  return 1;
}

void premios_contar(const Premio *v, int n, int *venceu, int *indicado) {
  int a = 0, b = 0;
  for (int i = 0; i < n; i++) {
    if (tem(v[i].nome, "Golden Raspberry")) continue;
    if (v[i].venceu) a++; else b++;
  }
  if (venceu) *venceu = a;
  if (indicado) *indicado = b;
}
