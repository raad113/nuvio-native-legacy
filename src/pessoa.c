#include "arabe.h"
#include "pessoa.h"
#include "cleanstream.h"   // cleanstream_base: os premios pelo servidor de pulos
#include <time.h>
#include "dados.h"
#include "idioma.h"
#include <SDL2/SDL.h>
#include "descoberta.h"
#include "ajustes.h"
#include "idbase.h"
#include "rede.h"
#include "js.h"
#include "premios.h"
#include <pthread.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>

#define TMDB "https://api.themoviedb.org/3"
#define PES_LER 800   // todos os creditos (o TMDB os da na ordem em que entraram: os novos no fim)

// Nomeada porque a ordenacao por popularidade precisa de uma variavel
// temporaria do mesmo tipo, e struct anonima nao permite declarar outra.
typedef struct {
  char t[120], p[80], y[8], po[160], im[16];
  // O credito de combined_credits NAO tem imdb_id — esse campo so existe no
  // endpoint detalhado do titulo. Sem guardar o id do TMDB e o tipo, nao havia
  // como traduzir o credito em nada que o Cinemeta entenda, e o OK nao fazia
  // coisa nenhuma (o `im` ficava sempre vazio).
  long tmdb;
  char tipo[8];          // "movie" ou "tv"
  double pop;
  int nota;              // nota do TMDB x10 (74 = 7,4); 0 = poucos votos ou nenhuma
} Credito;
static Credito cred[PES_MAX];
// Premios da pessoa (Wikidata), da mesma geracao que os creditos
#define PES_PREMIOS 160
static Premio premios[PES_PREMIOS];
static int nPremios, premiosProntos;
// The awards of the page's films and shows themselves (Best Picture belongs to the film), and the
// list the poster tags read: the person's awards plus the works' (dono, 19/12/2026: The Godfather
// had no tag on Coppola's page).
#define PES_OBRAS 1200
static Premio premiosTag[PES_PREMIOS + PES_OBRAS], obras[PES_OBRAS];
static int nPremiosTag, nObras;
// premiosTag = os da pessoa + os das obras (com a trava)
static void remontarTag(void) {
  nPremiosTag = 0;
  if (nPremios) { memcpy(premiosTag, premios, sizeof *premios * (size_t)nPremios); nPremiosTag = nPremios; }
  if (nObras) { memcpy(premiosTag + nPremiosTag, obras, sizeof *obras * (size_t)nObras); nPremiosTag += nObras; }
}
static time_t wikidataEsperarAte;   // 10 min sem perguntar depois de um HTTP 429
static int premiosObrasOk;          // os premios das obras desta pagina chegaram
static int nCred;

static char nome[80], foto[200], bio[1400], area[24];
static long idPedido;
static unsigned geracao;
typedef struct {
  long id;
  unsigned geracao;
  char nome[80], foto[200], imdb[24], tipo[16];
} Pedido;
static char nomeSemente[80], fotoSemente[200];
static char ctxImdb[24], ctxTipo[16];
static int  pronta, fioVivo, falhou;
static pthread_t fio;
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;

void pessoa_contexto_titulo(const char *imdb, const char *tipo) {
  pthread_mutex_lock(&trava);
  snprintf(ctxImdb, sizeof ctxImdb, "%s", imdb ? imdb : "");
  snprintf(ctxTipo, sizeof ctxTipo, "%s", tipo ? tipo : "");
  pthread_mutex_unlock(&trava);
}

static void codificar(const char *s, char *dst, size_t cap) {
  size_t z = 0;
  for (const unsigned char *c = (const unsigned char *)s; *c && z + 4 < cap; c++) {
    if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9'))
      dst[z++] = *c;
    else if (*c == ' ') dst[z++] = '+';
    else { snprintf(dst + z, 4, "%%%02X", *c); z += 3; }
  }
  dst[z] = 0;
}

static char normDobra(unsigned char c) {
  switch (c) {
    case 0xA0: case 0xA1: return 'a'; case 0xA2: return 'a'; case 0xA3: return 'a';
    case 0xA7: return 'c'; case 0xA9: return 'e'; case 0xAA: return 'e';
    case 0xAD: return 'i'; case 0xB3: return 'o'; case 0xB5: return 'o';
    case 0xBA: return 'u'; default: return 0;
  }
}

static void normNome(const char *s, char *dst, size_t tam) {
  const unsigned char *p = (const unsigned char *)(s ? s : "");
  size_t k = 0;
  while (*p && k + 1 < tam) {
    unsigned char c = *p++;
    char o = 0;
    if (c >= 'A' && c <= 'Z') o = (char)(c + 32);
    else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o = (char)c;
    else if (c == 0xC3 && *p && (o = normDobra(*p))) p++;
    else if (c >= 0x80) { dst[k++] = (char)c; continue; }
    if (o) dst[k++] = o;
  }
  dst[k] = 0;
}

static int mesmoNome(const char *a, const char *b) {
  char na[64], nb[64];
  if (!a[0] || !b[0]) return 0;
  if (!strcmp(a, b)) return 1;
  normNome(a, na, sizeof na);
  normNome(b, nb, sizeof nb);
  return na[0] && !strcmp(na, nb);
}


// Uma aparicao como si mesmo: genero de entrevistas/jornal/reality, ou o papel "Himself", "Herself",
// "Self" (com ou sem complemento, ex. "Self - Guest").
static int creditoProprio(const char *p, const char *fim, const char *papel) {
  const char *g = NULL;
  for (const char *q = p; q + 12 < fim && !g; q++) if (!strncmp(q, "\"genre_ids\"", 11)) g = q + 11;
  if (g) {
    const char *f = memchr(g, ']', (size_t)(fim - g));
    for (const char *q = g; f && q < f; q++)
      if (!strncmp(q, "10767", 5) || !strncmp(q, "10763", 5) || !strncmp(q, "10764", 5)) return 1;
  }
  if (!papel || !papel[0]) return 0;
  if (!strncasecmp(papel, "Himself", 7) || !strncasecmp(papel, "Herself", 7) || !strncasecmp(papel, "Themselves", 10)) return 1;
  return !strncasecmp(papel, "Self", 4) && (papel[4] == 0 || papel[4] == ' ' || papel[4] == '-' || papel[4] == ',' || papel[4] == '(');
}

// NUVIO CLEAN LEGACY: premios e indicacoes do Wikidata (premios.h), depois de a pagina aparecer.
// O SERVIDOR DE PULOS pergunta ao Wikidata e guarda 30 dias por pessoa e por obra (dono, 20/12/2026:
// "do the server version"; a TV perguntando sozinha levava "muitos pedidos" e a pagina ficava vazia).
// `caminho` comeca com "/api/awards/...". *st = 0 sem servidor ou sem resposta. O endereco nunca vai
// para o registro.
static char *premiosDoServidor(const char *caminho, int *st) {
  const char *b = cleanstream_base();
  *st = 0;
  if (!b || !b[0]) return NULL;
  size_t lb = strlen(b);
  while (lb && b[lb - 1] == '/') lb--;
  char url[1400];
  if (snprintf(url, sizeof url, "%.*s%s", (int)lb, b, caminho) >= (int)sizeof url) return NULL;
  const char *cab[] = { "Accept: application/json", NULL };
  char *c = rede_baixar_st(url, 60, cab, st);   // the first time the server may wait up to 55 s for Wikidata
  if (c && (*st < 200 || *st > 299)) { free(c); c = NULL; }
  return c;
}

static void buscarPremios(unsigned g, long id) {
  char url[2400];
  if (premios_url(url, sizeof url, id) <= 0) return;
  // GUARDADO NA TV por 30 dias (premios mudam pouco): a pagina abre com os premios na hora e o Wikidata
  // nao e perguntado de novo. "premios-<id>.json": "<epoca>\n<resposta>".
  char arq[48]; snprintf(arq, sizeof arq, "premios-%ld.json", id);
  char *corpo = NULL; int st = 0;
  { char *g = dados_ler(arq);
    long quando = g ? atol(g) : 0;
    const char *nl = g ? strchr(g, '\n') : NULL;
    if (nl && quando > 0 && time(NULL) - quando < 30L * 24 * 3600) { corpo = strdup(nl + 1); st = 200; }
    free(g); }
  // Primeiro o servidor. Ele so falta (404) enquanto nao foi atualizado: ai o Wikidata direto, como antes.
  if (!corpo) {
    char cam[64]; snprintf(cam, sizeof cam, "/api/awards/person/%ld", id);
    int sst = 0; corpo = premiosDoServidor(cam, &sst);
    if (corpo) {
      st = 200;
      size_t n = strlen(corpo) + 32; char *gr = malloc(n);
      if (gr) { snprintf(gr, n, "%ld\n%s", (long)time(NULL), corpo); dados_gravar(arq, gr); free(gr); }
    } else if (sst != 404 && sst != 0) {
      printf("[pessoa] awards from the server: HTTP %d (asked again in a minute)\n", sst); fflush(stdout);
      return;
    }
  }
  // Depois de um "muitos pedidos" (HTTP 429, log do dono 19/12/2026), 10 min sem perguntar
  if (!corpo && time(NULL) < wikidataEsperarAte) { printf("[pessoa] awards from Wikidata: waiting after HTTP 429\n"); fflush(stdout); return; }
  if (!corpo) {
    // O Wikidata pede um User-Agent que diga quem chama e como achar o projeto (a pagina publica do
    // app; nada de quem usa). Sem isso ele respondia 429 para a TV.
    const char *cab[] = { "User-Agent: NuvioCleanLegacy/3.0 (https://github.com/raad113/nuvio-native-legacy; TV app)",
                          "Accept: application/sparql-results+json", NULL };
    corpo = rede_baixar_st(url, 25, cab, &st);
    if (st == 429) wikidataEsperarAte = time(NULL) + 600;
    // Uma tentativa a mais quando nao veio nada (rede lenta), nunca depois de um 429
    else if (!corpo || st < 200 || st > 299) { free(corpo); corpo = NULL; SDL_Delay(1500); st = 0; corpo = rede_baixar_st(url, 25, cab, &st); }
    if (corpo && (st < 200 || st > 299)) { printf("[pessoa] awards from Wikidata: HTTP %d: %.120s\n", st, corpo); free(corpo); corpo = NULL; }
    if (corpo) {
      size_t n = strlen(corpo) + 32; char *g = malloc(n);
      if (g) { snprintf(g, n, "%ld\n%s", (long)time(NULL), corpo); dados_gravar(arq, g); free(g); }
    }
  }
  Premio *v = corpo ? calloc(PES_PREMIOS, sizeof *v) : NULL;
  int n = v ? premios_ler(corpo, v, PES_PREMIOS) : -1;
  if (!corpo) printf("[pessoa] awards from Wikidata: no answer (HTTP %d)\n", st);
  free(corpo);
  pthread_mutex_lock(&trava);
  if (g == geracao) {
    nPremios = n > 0 ? n : 0;
    if (n > 0) memcpy(premios, v, sizeof *v * (size_t)n);
    premiosProntos = n >= 0;
    remontarTag();
  }
  pthread_mutex_unlock(&trava);
  free(v);
  // Quantos casam com os creditos desta pagina (o resto e de trabalhos fora dela ou sem trabalho)
  int casam = 0;
  pthread_mutex_lock(&trava);
  for (int i = 0; g == geracao && i < nCred; i++) {
    char l[160];
    if (premios_linha(premios, nPremios, cred[i].tmdb, cred[i].tipo, cred[i].im, l, sizeof l, "W", "N")) casam++;
  }
  pthread_mutex_unlock(&trava);
  printf("[pessoa] awards from Wikidata: %d, on %d title(s) of this page\n", n, casam); fflush(stdout);
}

// Os premios das obras da pagina (uma pergunta so ao Wikidata, guardada 30 dias como a da pessoa)
static void buscarPremiosObras(unsigned g, long id) {
  long fil[PES_MAX], ser[PES_MAX]; int nf = 0, ns = 0;
  pthread_mutex_lock(&trava);
  for (int i = 0; g == geracao && i < nCred; i++) {
    if (cred[i].tmdb <= 0) continue;
    if (!strcmp(cred[i].tipo, "tv")) { if (ns < PES_MAX) ser[ns++] = cred[i].tmdb; }
    else if (nf < PES_MAX) fil[nf++] = cred[i].tmdb;
  }
  pthread_mutex_unlock(&trava);
  char url[4000];
  if (premios_url_obras(url, sizeof url, fil, nf, ser, ns) <= 0) {
    pthread_mutex_lock(&trava); if (g == geracao) premiosObrasOk = 1; pthread_mutex_unlock(&trava);
    return;
  }
  char arq[56]; snprintf(arq, sizeof arq, "premios-obras-%ld.json", id);
  char *corpo = NULL; int st = 0;
  { char *gr = dados_ler(arq);
    long quando = gr ? atol(gr) : 0;
    const char *nl = gr ? strchr(gr, '\n') : NULL;
    if (nl && quando > 0 && time(NULL) - quando < 30L * 24 * 3600) { corpo = strdup(nl + 1); st = 200; }
    free(gr); }
  if (!corpo) {   // primeiro o servidor (ver premiosDoServidor)
    char cam[1300]; size_t k = (size_t)snprintf(cam, sizeof cam, "/api/awards/works?movie=");
    for (int i = 0; i < nf && k + 14 < sizeof cam; i++) k += (size_t)snprintf(cam + k, sizeof cam - k, "%s%ld", i ? "," : "", fil[i]);
    k += (size_t)snprintf(cam + k, sizeof cam - k, "&tv=");
    for (int i = 0; i < ns && k + 14 < sizeof cam; i++) k += (size_t)snprintf(cam + k, sizeof cam - k, "%s%ld", i ? "," : "", ser[i]);
    int sst = 0; corpo = premiosDoServidor(cam, &sst);
    if (corpo) {
      st = 200;
      size_t n = strlen(corpo) + 32; char *gr = malloc(n);
      if (gr) { snprintf(gr, n, "%ld\n%s", (long)time(NULL), corpo); dados_gravar(arq, gr); free(gr); }
    } else if (sst != 404 && sst != 0) {
      printf("[pessoa] film awards from the server: HTTP %d (asked again in a minute)\n", sst); fflush(stdout);
      return;
    }
  }
  if (!corpo && time(NULL) < wikidataEsperarAte) return;
  if (!corpo) {
    const char *cab[] = { "User-Agent: NuvioCleanLegacy/3.0 (https://github.com/raad113/nuvio-native-legacy; TV app)",
                          "Accept: application/sparql-results+json", NULL };
    corpo = rede_baixar_st(url, 30, cab, &st);
    if (st == 429) wikidataEsperarAte = time(NULL) + 600;
    if (corpo && (st < 200 || st > 299)) { printf("[pessoa] film awards from Wikidata: HTTP %d\n", st); free(corpo); corpo = NULL; }
    if (corpo) {
      size_t n = strlen(corpo) + 32; char *gr = malloc(n);
      if (gr) { snprintf(gr, n, "%ld\n%s", (long)time(NULL), corpo); dados_gravar(arq, gr); free(gr); }
    }
  }
  if (!corpo) { printf("[pessoa] film awards from Wikidata: no answer (HTTP %d)\n", st); fflush(stdout); return; }
  Premio *v = calloc(PES_OBRAS, sizeof *v);
  int n = v ? premios_ler(corpo, v, PES_OBRAS) : -1;
  free(corpo);
  int casam = 0;
  pthread_mutex_lock(&trava);
  if (g == geracao && n >= 0) premiosObrasOk = 1;
  if (g == geracao && n > 0) {
    memcpy(obras, v, sizeof *v * (size_t)n); nObras = n;
    remontarTag();
    for (int i = 0; i < nCred; i++) { char t[32]; if (premios_selo(premiosTag, nPremiosTag, cred[i].tmdb, cred[i].tipo, cred[i].im, t, sizeof t, NULL, NULL)) casam++; }
  }
  pthread_mutex_unlock(&trava);
  free(v);
  printf("[pessoa] film awards from Wikidata: %d, %d title(s) of this page with a tag\n", n, casam); fflush(stdout);
}

// NUVIO CLEAN LEGACY: O SELO "VISTO" NA FILMOGRAFIA. O historico (Trakt e local) e indexado
// pelo IMDb, e o combined_credits so traz o id do TMDB: sem traduzir, nenhum cartao achava o
// historico e o selo nunca aparecia (dono, 19/12/2026). Depois de a pagina aparecer, um
// external_ids por credito (no maximo PES_MAX, um de cada vez), so enquanto a mesma pessoa
// esta aberta.
static void resolverImdbs(unsigned g) {
  const char *chave = desc_chave_tmdb()[0] ? desc_chave_tmdb() : desc_chave_tmdb_reserva();
  if (!chave || !chave[0]) return;
  int achados = 0;
  for (int i = 0; i < PES_MAX; i++) {
    long tmdb = 0; char tipo[8] = "";
    pthread_mutex_lock(&trava);
    int vale = g == geracao && i < nCred;
    if (vale && !cred[i].im[0]) { tmdb = cred[i].tmdb; snprintf(tipo, sizeof tipo, "%s", cred[i].tipo); }
    pthread_mutex_unlock(&trava);
    if (!vale) return;
    if (tmdb <= 0) continue;
    char url[200], im[16] = "";
    snprintf(url, sizeof url, "%s/%s/%ld/external_ids?api_key=%s", TMDB, !strcmp(tipo, "tv") ? "tv" : "movie", tmdb, chave);
    char *corpo = rede_baixar(url, 15);
    if (corpo) { js_texto(corpo, NULL, "imdb_id", im, sizeof im); free(corpo); }
    if (!idbase_e_imdb(im)) continue;
    pthread_mutex_lock(&trava);
    if (g == geracao && i < nCred && cred[i].tmdb == tmdb && !cred[i].im[0]) { memcpy(cred[i].im, im, sizeof im); achados++; }
    pthread_mutex_unlock(&trava);
  }
  printf("[pessoa] imdb ids found for %d credits (watched marks)\n", achados); fflush(stdout);
}

static long resolverId(const char *nomeAlvo, const char *imdb, const char *tipo) {
  const char *chave = desc_chave_tmdb();
  char url[700], enc[300], *corpo = NULL;
  long idPessoa = 0, idTitulo = 0;
  int serie = !strcmp(tipo, "series");
  if (!chave || !chave[0] || !ajustes_tmdb_elenco() || !nomeAlvo[0]) return 0;
  if (idbase_e_imdb(imdb)) {
    snprintf(url, sizeof url, "%s/find/%s?api_key=%s&external_source=imdb_id",
             TMDB, imdb, chave);
    corpo = rede_baixar(url, 20);
    if (corpo) {
      const char *p = js_array(corpo, NULL, serie ? "tv_results" : "movie_results");
      if (p) idTitulo = (long)js_num(p, js_fim(p), "id", 0);
      free(corpo);
    }
  }
  if (idTitulo > 0) {
    snprintf(url, sizeof url, "%s/%s/%ld/credits?api_key=%s&language=%s",
             TMDB, serie ? "tv" : "movie", idTitulo, chave, desc_tmdb_idioma());
    corpo = rede_baixar(url, 20);
    if (corpo) {
      const char *p = js_array(corpo, NULL, "cast");
      while (p && !idPessoa) {
        const char *f = js_fim(p);
        char nome[96] = "";
        js_texto(p, f, "name", nome, sizeof nome);
        if (mesmoNome(nome, nomeAlvo)) idPessoa = (long)js_num(p, f, "id", 0);
        p = js_prox(f);
      }
      free(corpo);
    }
  }
  if (!idPessoa) {
    codificar(nomeAlvo, enc, sizeof enc);
    snprintf(url, sizeof url, "%s/search/person?api_key=%s&language=%s&query=%s",
             TMDB, chave, desc_tmdb_idioma(), enc);
    corpo = rede_baixar(url, 20);
    if (corpo) {
      const char *r = js_array(corpo, NULL, "results");
      int correspondencias = 0;
      while (r) {
        const char *fr = js_fim(r);
        char nome[96] = "";
        js_texto(r, fr, "name", nome, sizeof nome);
        if (mesmoNome(nome, nomeAlvo)) {
          if (++correspondencias > 1) { idPessoa = 0; break; }
          idPessoa = (long)js_num(r, fr, "id", 0);
        }
        r = js_prox(fr);
      }
      free(corpo);
    }
  }
  return idPessoa;
}

// known_for_department vem em ingles do TMDB mesmo com language=pt-BR.
static const char *traduzArea(const char *s) {
  if (!strcmp(s, "Acting"))    return "Atua\xc3\xa7\xc3\xa3" "o";
  if (!strcmp(s, "Directing")) return "Dire\xc3\xa7\xc3\xa3" "o";
  if (!strcmp(s, "Writing"))   return "Roteiro";
  if (!strcmp(s, "Production"))return "Produ\xc3\xa7\xc3\xa3" "o";
  if (!strcmp(s, "Sound"))     return "Som";
  if (!strcmp(s, "Camera"))    return "Fotografia";
  return s;
}

static void buscarPedido(const Pedido *pedido) {
  char url[400], *corpo;
  long id = pedido->id;
  const char *chave = desc_chave_tmdb();

  if (!chave || !chave[0]) return;
  if (id <= 0)
    id = resolverId(pedido->nome, pedido->imdb, pedido->tipo);
  if (id <= 0) return;
  pthread_mutex_lock(&trava);
  int atual = pedido->geracao == geracao;
  pthread_mutex_unlock(&trava);
  if (!atual) return;

  // O MESMO pedido do web (castDetailScreen.js:204): a ficha e os creditos
  // combinados numa chamada so. Separado seriam dois pedidos para desenhar uma
  // tela — e o segundo so serve se o primeiro deu certo.
  snprintf(url, sizeof url,
           "%s/person/%ld?api_key=%s&language=%s"
           "&append_to_response=combined_credits", TMDB, id, chave, desc_tmdb_idioma());
  corpo = rede_baixar(url, 20);
  if (!corpo) return;

  {
    char n[80] = "", f[160] = "", b[1400] = "", a[24] = "";
    // NUVIO CLEAN LEGACY: le ate PES_LER creditos (antes parava nos primeiros 24 da ordem do TMDB,
    // e trabalhos conhecidos ficavam de fora), escolhe os PES_MAX mais populares e os poe por ano.
    Credito *ach = calloc(PES_LER, sizeof *ach);
    int k = 0;
    if (!ach) { free(corpo); return; }

    js_texto(corpo, NULL, "name", n, sizeof n);
    js_texto(corpo, NULL, "biography", b, sizeof b);
    js_texto(corpo, NULL, "known_for_department", a, sizeof a);
    { char caminho[128] = "";
      if (js_texto(corpo, NULL, "profile_path", caminho, sizeof caminho) &&
          caminho[0] == '/')
        snprintf(f, sizeof f, "https://image.tmdb.org/t/p/w342%s", caminho); }

    // `combined_credits.cast` — o array vem depois da chave, e js_array acha o
    // primeiro "cast" do documento. O objeto raiz nao tem outro "cast", entao
    // e este.
    { const char *p = js_array(corpo, NULL, "cast");
      while (p && k < PES_LER) {
        const char *fim = js_fim(p);
        char data[16] = "", caminho[128] = "";
        ach[k].t[0] = ach[k].p[0] = ach[k].y[0] = ach[k].po[0] = ach[k].im[0] = 0;
        // Filme tem "title"/"release_date"; serie tem "name"/"first_air_date".
        if (!js_texto(p, fim, "title", ach[k].t, sizeof ach[k].t))
          js_texto(p, fim, "name", ach[k].t, sizeof ach[k].t);
        arabe_titulo_tmdb(p, fim, ach[k].t, sizeof ach[k].t);
        js_texto(p, fim, "character", ach[k].p, sizeof ach[k].p);
        if (!js_texto(p, fim, "release_date", data, sizeof data))
          js_texto(p, fim, "first_air_date", data, sizeof data);
        if (strlen(data) >= 4) { memcpy(ach[k].y, data, 4); ach[k].y[4] = 0; }
        if (js_texto(p, fim, "poster_path", caminho, sizeof caminho) &&
            caminho[0] == '/')
          snprintf(ach[k].po, sizeof ach[k].po,
                   "https://image.tmdb.org/t/p/w342%s", caminho);
        js_texto(p, fim, "imdb_id", ach[k].im, sizeof ach[k].im);
        ach[k].tmdb = (long)js_num(p, fim, "id", 0.0);
        ach[k].tipo[0] = 0;
        js_texto(p, fim, "media_type", ach[k].tipo, sizeof ach[k].tipo);
        ach[k].pop = js_num(p, fim, "popularity", 0.0);
        // Fora: programa de entrevistas, jornal e reality (generos 10767, 10763, 10764) e os papeis
        // "Himself"/"Herself"/"Self" (dono, 19/12/2026: as aparicoes em talk shows tomavam o lugar dos filmes)
        if (creditoProprio(p, fim, ach[k].p)) { p = js_prox(fim); continue; }
        // A pessoa pelo proprio nome no papel ("Sylvester Stallone - Guest"): aparicao, nao papel
        if (n[0] && ach[k].p[0] && strstr(ach[k].p, n)) { p = js_prox(fim); continue; }
        // Serie: so papel fixo (5 episodios ou mais). O TMDB da a uma participacao de um episodio a
        // popularidade da serie inteira, e Las Vegas, Kojak e o Muppet Show passavam na frente de Creed
        // (foto do dono, 19/12/2026)
        if (!strcmp(ach[k].tipo, "tv") && js_num(p, fim, "episode_count", 0.0) < 5) { p = js_prox(fim); continue; }
        // A nota so com votos bastantes: um 10,0 de dois votos nao diz nada
        ach[k].nota = js_num(p, fim, "vote_count", 0.0) >= 20 ? (int)(js_num(p, fim, "vote_average", 0.0) * 10.0 + 0.5) : 0;
        // O mesmo titulo duas vezes (dois papeis, varias temporadas): fica o primeiro
        { int rep = 0;
          for (int q = 0; q < k && !rep; q++) rep = ach[q].tmdb && ach[q].tmdb == ach[k].tmdb && !strcmp(ach[q].tipo, ach[k].tipo);
          if (ach[k].t[0] && !rep) k++; }
        p = js_prox(fim);
      } }

    // NUVIO CLEAN LEGACY: direcao e roteiro tambem (dono, 19/12/2026: a filmografia de Francis Ford
    // Coppola mostrava so as pontas como ator). Do "crew": job Director -> "Diretor"; Screenplay, Writer,
    // Story -> "Roteirista". Um titulo que ja esta (atuou e dirigiu) ganha o trabalho no papel.
    { const char *p = js_array(corpo, NULL, "crew");
      while (p && k < PES_LER) {
        const char *fim = js_fim(p);
        char job[32] = "", tipo[8] = "";
        js_texto(p, fim, "job", job, sizeof job);
        const char *papel = !strcmp(job, "Director") ? i18n("Diretor")
                          : !strcmp(job, "Creator") ? i18n("Criador")   // quem criou uma serie
                          : (!strcmp(job, "Screenplay") || !strcmp(job, "Writer") || !strcmp(job, "Story")) ? i18n("Roteirista") : NULL;
        if (!papel) { p = js_prox(fim); continue; }
        long tmdb = (long)js_num(p, fim, "id", 0.0);
        js_texto(p, fim, "media_type", tipo, sizeof tipo);
        int ja = -1;
        for (int q = 0; q < k && ja < 0; q++) if (ach[q].tmdb == tmdb && !strcmp(ach[q].tipo, tipo)) ja = q;
        if (ja >= 0) {
          // Ja na lista: o trabalho vai na frente do papel ("Diretor · Michael"), uma vez so
          if (!strstr(ach[ja].p, papel)) {
            char junto[80];
            snprintf(junto, sizeof junto, "%s%s%s", papel, ach[ja].p[0] ? " \xc2\xb7 " : "", ach[ja].p);
            snprintf(ach[ja].p, sizeof ach[ja].p, "%s", junto);
          }
          p = js_prox(fim); continue;
        }
        if (!strcmp(tipo, "tv") && strcmp(job, "Director") && strcmp(job, "Creator")) { p = js_prox(fim); continue; }   // roteiro de episodio solto
        Credito *c = &ach[k];
        memset(c, 0, sizeof *c);
        char data[16] = "", caminho[128] = "";
        if (!js_texto(p, fim, "title", c->t, sizeof c->t)) js_texto(p, fim, "name", c->t, sizeof c->t);
        arabe_titulo_tmdb(p, fim, c->t, sizeof c->t);
        if (!js_texto(p, fim, "release_date", data, sizeof data)) js_texto(p, fim, "first_air_date", data, sizeof data);
        if (strlen(data) >= 4) { memcpy(c->y, data, 4); c->y[4] = 0; }
        if (js_texto(p, fim, "poster_path", caminho, sizeof caminho) && caminho[0] == '/')
          snprintf(c->po, sizeof c->po, "https://image.tmdb.org/t/p/w342%s", caminho);
        snprintf(c->p, sizeof c->p, "%s", papel);
        c->tmdb = tmdb;
        snprintf(c->tipo, sizeof c->tipo, "%s", tipo);
        c->pop = js_num(p, fim, "popularity", 0.0);
        c->nota = js_num(p, fim, "vote_count", 0.0) >= 20 ? (int)(js_num(p, fim, "vote_average", 0.0) * 10.0 + 0.5) : 0;
        if (c->t[0]) k++;
        p = js_prox(fim);
      } }

    // Por POPULARIDADE, como o web (`right.popularity - left.popularity`). A
    // ordem que o TMDB devolve e cronologica, e com ela os trabalhos pelos
    // quais a pessoa e conhecida ficam no fim da lista.
    { int i, j;
      for (i = 1; i < k; i++) {
        Credito tmp = ach[i];
        for (j = i; j > 0 && ach[j-1].pop < tmp.pop; j--) ach[j] = ach[j-1];
        ach[j] = tmp;
      } }
    // POR ANO, o mais novo primeiro (dono, 19/12/2026: "the filmography is not ordered by year"),
    // entre os PES_MAX mais conhecidos; sem ano (anunciado, sem data) vai para o fim.
    if (k > PES_MAX) k = PES_MAX;
    { int i, j;
      for (i = 1; i < k; i++) {
        Credito tmp = ach[i];
        int at = tmp.y[0] ? atoi(tmp.y) : -1;
        for (j = i; j > 0 && (ach[j-1].y[0] ? atoi(ach[j-1].y) : -1) < at; j--) ach[j] = ach[j-1];
        ach[j] = tmp;
      } }

    pthread_mutex_lock(&trava);
    if (pedido->geracao == geracao && n[0]) {
      idPedido = id;
      int i;
      snprintf(nome, sizeof nome, "%s", n[0] ? n : pedido->nome);
      snprintf(foto, sizeof foto, "%s", f[0] ? f : pedido->foto);
      snprintf(bio,  sizeof bio,  "%s", b);
      snprintf(area, sizeof area, "%s", a[0] ? traduzArea(a) : "");
      for (i = 0; i < k; i++) {
        snprintf(cred[i].t, sizeof cred[i].t, "%s", ach[i].t);
        snprintf(cred[i].p,  sizeof cred[i].p,  "%s", ach[i].p);
        snprintf(cred[i].y,    sizeof cred[i].y,    "%s", ach[i].y);
        snprintf(cred[i].po, sizeof cred[i].po, "%s", ach[i].po);
        snprintf(cred[i].im,   sizeof cred[i].im,   "%s", ach[i].im);
        cred[i].tmdb = ach[i].tmdb;
        cred[i].nota = ach[i].nota;
        snprintf(cred[i].tipo, sizeof cred[i].tipo, "%s", ach[i].tipo);
      }
      nCred = k;
      pronta = 1;
    }
    pthread_mutex_unlock(&trava);
    printf("[pessoa] %ld %s -> %d creditos\n", id, n, k); fflush(stdout);
    free(ach);
  }
  free(corpo);
  buscarPremios(pedido->geracao, id);
  buscarPremiosObras(pedido->geracao, id);
  resolverImdbs(pedido->geracao);
  // DE NOVO SOZINHO enquanto a pagina estiver aberta (dono, 20/12/2026: a pagina de Marlon Brando sem
  // nenhum premio; o Wikidata tem 18): uma vez por minuto, ate 6 vezes, o que nao veio (resposta
  // ruim, rede ou a espera de 10 min depois de um HTTP 429). Sai assim que outra pessoa e aberta.
  for (int vez = 0; vez < 6; vez++) {
    int falta;
    pthread_mutex_lock(&trava); falta = pedido->geracao == geracao && (!premiosProntos || !premiosObrasOk); pthread_mutex_unlock(&trava);
    if (!falta) break;
    for (int s2 = 0; s2 < 60; s2++) {
      SDL_Delay(1000);
      int outra; pthread_mutex_lock(&trava); outra = pedido->geracao != geracao; pthread_mutex_unlock(&trava);
      if (outra) return;
    }
    if (time(NULL) < wikidataEsperarAte) continue;
    printf("[pessoa] awards: trying Wikidata again (%d)\n", vez + 1); fflush(stdout);
    pthread_mutex_lock(&trava); int pessoaOk = premiosProntos; pthread_mutex_unlock(&trava);
    if (!pessoaOk) buscarPremios(pedido->geracao, id);
    buscarPremiosObras(pedido->geracao, id);
  }
}

static void *buscar(void *arg) {
  (void)arg;
  pthread_mutex_lock(&trava);
  for (;;) {
    Pedido pedido = { .id = idPedido, .geracao = geracao };
    snprintf(pedido.nome, sizeof pedido.nome, "%s", nomeSemente);
    snprintf(pedido.foto, sizeof pedido.foto, "%s", fotoSemente);
    snprintf(pedido.imdb, sizeof pedido.imdb, "%s", ctxImdb);
    snprintf(pedido.tipo, sizeof pedido.tipo, "%s", ctxTipo);
    pthread_mutex_unlock(&trava);
    buscarPedido(&pedido);
    pthread_mutex_lock(&trava);
    if (pedido.geracao != geracao) continue;
    falhou = !pronta;
    fioVivo = 0;
    pthread_mutex_unlock(&trava);
    return NULL;
  }
}

void pessoa_pedir(long tmdbId, const char *nomeConhecido, const char *fotoConhecida) {
  if (tmdbId <= 0 && !(nomeConhecido && nomeConhecido[0])) return;
  pthread_mutex_lock(&trava);
  if (tmdbId > 0 && idPedido == tmdbId && pronta) { pthread_mutex_unlock(&trava); return; }
  geracao++;
  idPedido = tmdbId;
  nCred = 0; pronta = 0; falhou = 0; bio[0] = 0; area[0] = 0;
  nPremios = 0; premiosProntos = 0; nPremiosTag = 0; nObras = 0; premiosObrasOk = 0;
  // O nome e a foto que o elenco ja tinha entram na hora, para a tela abrir
  // com conteudo em vez de vazia enquanto a rede responde.
  snprintf(nomeSemente, sizeof nomeSemente, "%s", nomeConhecido ? nomeConhecido : "");
  snprintf(fotoSemente, sizeof fotoSemente, "%s", fotoConhecida ? fotoConhecida : "");
  snprintf(nome, sizeof nome, "%s", nomeSemente);
  snprintf(foto, sizeof foto, "%s", fotoSemente);
  // One worker drains the latest selection; older results cannot publish.
  if (!fioVivo) {
    fioVivo = 1;
    if (pthread_create(&fio, NULL, buscar, NULL) != 0) {
      fioVivo = 0;
      falhou = 1;
    } else pthread_detach(fio);
  }
  pthread_mutex_unlock(&trava);
}

int pessoa_falhou(void) {
  pthread_mutex_lock(&trava);
  int erro = falhou;
  pthread_mutex_unlock(&trava);
  return erro;
}
int  pessoa_pronta(void)     { return pronta; }
const char *pessoa_nome(void){ return nome; }
const char *pessoa_foto(void){ return foto; }
const char *pessoa_bio(void) { return bio; }
const char *pessoa_area(void){ return area; }

long pessoa_id(void) { pthread_mutex_lock(&trava); long v = idPedido; pthread_mutex_unlock(&trava); return v; }
int pessoa_n_creditos(void)  { return nCred; }
const char *pessoa_credito_titulo(int i) {
  return (i >= 0 && i < nCred) ? cred[i].t : "";
}
const char *pessoa_credito_papel(int i) {
  return (i >= 0 && i < nCred) ? cred[i].p : "";
}
const char *pessoa_credito_ano(int i) {
  return (i >= 0 && i < nCred) ? cred[i].y : "";
}
const char *pessoa_credito_poster(int i) {
  return (i >= 0 && i < nCred) ? cred[i].po : "";
}
const char *pessoa_credito_imdb(int i) {
  return (i >= 0 && i < nCred) ? cred[i].im : "";
}
long pessoa_credito_tmdb(int i) {
  return (i >= 0 && i < nCred) ? cred[i].tmdb : 0;
}
const char *pessoa_credito_tipo(int i) {
  return (i >= 0 && i < nCred) ? cred[i].tipo : "";
}
int pessoa_credito_nota(int i) {
  return (i >= 0 && i < nCred) ? cred[i].nota : 0;
}
int pessoa_premios_linha(int i, char *dst, size_t tam, const char *venceu, const char *indicado) {
  if (!dst || !tam) return 0;
  dst[0] = 0;
  pthread_mutex_lock(&trava);
  int r = i >= 0 && i < nCred && nPremios > 0 &&
          premios_linha(premios, nPremios, cred[i].tmdb, cred[i].tipo, cred[i].im, dst, tam, venceu, indicado);
  pthread_mutex_unlock(&trava);
  return r;
}
int pessoa_premios_selo(int i, char *dst, size_t tam, int *venceu, int *outros) {
  if (!dst || !tam) return 0;
  dst[0] = 0;
  pthread_mutex_lock(&trava);
  int r = i >= 0 && i < nCred && nPremiosTag > 0 &&
          premios_selo(premiosTag, nPremiosTag, cred[i].tmdb, cred[i].tipo, cred[i].im, dst, tam, venceu, outros);
  pthread_mutex_unlock(&trava);
  return r;
}
int pessoa_premios_total(int *venceu, int *indicado) {
  pthread_mutex_lock(&trava);
  int r = premiosProntos && nPremios > 0;
  premios_contar(premios, nPremios, venceu, indicado);
  pthread_mutex_unlock(&trava);
  return r;
}
