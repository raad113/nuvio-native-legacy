// Nuvio Clean Legacy: awards from Wikidata on the cast page.   bash tests/premios.sh
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "premios.h"

// A SPARQL JSON answer as Wikidata gives it (shortened)
static const char *RESP =
  "{\"head\":{\"vars\":[\"awardLabel\",\"won\",\"tm\",\"tt\",\"imdb\",\"ano\"]},\"results\":{\"bindings\":["
  "{\"awardLabel\":{\"xml:lang\":\"en\",\"type\":\"literal\",\"value\":\"Golden Globe Award for Best Supporting Actor - Motion Picture\"},"
   "\"won\":{\"datatype\":\"http://www.w3.org/2001/XMLSchema#integer\",\"type\":\"literal\",\"value\":\"1\"},"
   "\"tm\":{\"type\":\"literal\",\"value\":\"312221\"},\"imdb\":{\"type\":\"literal\",\"value\":\"tt3076658\"},"
   "\"ano\":{\"datatype\":\"http://www.w3.org/2001/XMLSchema#integer\",\"type\":\"literal\",\"value\":\"2016\"}},"
  "{\"awardLabel\":{\"xml:lang\":\"en\",\"type\":\"literal\",\"value\":\"Academy Award for Best Supporting Actor\"},"
   "\"won\":{\"type\":\"literal\",\"value\":\"0\"},\"tm\":{\"type\":\"literal\",\"value\":\"312221\"},"
   "\"ano\":{\"type\":\"literal\",\"value\":\"2016\"}},"
  "{\"awardLabel\":{\"xml:lang\":\"en\",\"type\":\"literal\",\"value\":\"Academy Award for Best Actor\"},"
   "\"won\":{\"type\":\"literal\",\"value\":\"0\"},\"tm\":{\"type\":\"literal\",\"value\":\"1366\"}},"
  "{\"awardLabel\":{\"xml:lang\":\"en\",\"type\":\"literal\",\"value\":\"Academy Award for Best Actor\"},"
   "\"won\":{\"type\":\"literal\",\"value\":\"0\"},\"tm\":{\"type\":\"literal\",\"value\":\"1366\"}},"
  "{\"awardLabel\":{\"xml:lang\":\"en\",\"type\":\"literal\",\"value\":\"Golden Raspberry Award for Worst Actor\"},"
   "\"won\":{\"type\":\"literal\",\"value\":\"1\"},\"tm\":{\"type\":\"literal\",\"value\":\"1368\"}},"
  "{\"awardLabel\":{\"xml:lang\":\"en\",\"type\":\"literal\",\"value\":\"Hollywood Walk of Fame star\"},"
   "\"won\":{\"type\":\"literal\",\"value\":\"1\"}},"
  "{\"awardLabel\":{\"xml:lang\":\"en\",\"type\":\"literal\",\"value\":\"Primetime Emmy Award for Outstanding Lead Actor\"},"
   "\"won\":{\"type\":\"literal\",\"value\":\"0\"},\"tt\":{\"type\":\"literal\",\"value\":\"1405\"}}"
  "]}}";

static void le_a_resposta(void) {
  Premio v[16];
  int n = premios_ler(RESP, v, 16);
  assert(n == 6);                                  // the repeated row is kept once
  assert(v[0].venceu == 1 && v[0].tmdb_filme == 312221 && !strcmp(v[0].imdb, "tt3076658") && v[0].ano == 2016);
  assert(!strncmp(v[0].nome, "Golden Globe Award", 18));
  assert(v[5].tmdb_serie == 1405 && v[5].tmdb_filme == 0);
  assert(premios_ler("not json", v, 16) == -1);
  assert(premios_ler("{\"results\":{\"bindings\":[]}}", v, 16) == 0);
}

// Wikidata's real answer is spaced out ("awardLabel" : { ... "value" : "1" })
static void resposta_com_espacos(void) {
  const char *j = "{\n  \"results\" : {\n    \"bindings\" : [ {\n      \"won\" : {\n        \"type\" : \"literal\",\n        \"value\" : \"1\"\n      },\n"
    "      \"awardLabel\" : {\n        \"xml:lang\" : \"en\",\n        \"type\" : \"literal\",\n        \"value\" : \"Golden Globe Award for Best Supporting Actor\"\n      },\n"
    "      \"tm\" : {\n        \"type\" : \"literal\",\n        \"value\" : \"312221\"\n      }\n    } ]\n  }\n}";
  Premio v[4];
  assert(premios_ler(j, v, 4) == 1 && v[0].venceu == 1 && v[0].tmdb_filme == 312221 && !strncmp(v[0].nome, "Golden Globe", 12));
}

static void nomes_curtos(void) {
  char b[48];
  premios_curto("Academy Award for Best Actor", b, sizeof b); assert(!strcmp(b, "Oscar"));
  premios_curto("Golden Globe Award for Best Actor", b, sizeof b); assert(!strcmp(b, "Golden Globe"));
  premios_curto("BAFTA Award for Best Actor", b, sizeof b); assert(!strcmp(b, "BAFTA"));
  premios_curto("Golden Raspberry Award for Worst Actor", b, sizeof b); assert(!strcmp(b, "Razzie (worst)"));
  premios_curto("Primetime Emmy Award for Outstanding Lead Actor", b, sizeof b); assert(!strcmp(b, "Emmy"));
  premios_curto("Saturn Award for Best Actor", b, sizeof b); assert(!strcmp(b, "Saturn Award"));
  premios_curto("David di Donatello for Best Foreign Actor", b, sizeof b); assert(!strcmp(b, "David di Donatello"));
}

static void linha_do_cartaz(void) {
  Premio v[16]; int n = premios_ler(RESP, v, 16); char b[160];
  // Creed: won a Golden Globe, nominated for an Oscar
  assert(premios_linha(v, n, 312221, "movie", "", b, sizeof b, "Won", "Nominated") == 1);
  assert(!strcmp(b, "Won: Golden Globe \xc2\xb7 Nominated: Oscar"));
  // Rocky: one nomination (the repeat counts once)
  assert(premios_linha(v, n, 1366, "movie", "", b, sizeof b, "Won", "Nominated") == 1 && !strcmp(b, "Nominated: Oscar"));
  // A show is matched by its TV id, not a film with the same number
  assert(premios_linha(v, n, 1405, "tv", "", b, sizeof b, "Won", "Nominated") == 1 && !strcmp(b, "Nominated: Emmy"));
  assert(premios_linha(v, n, 1405, "movie", "", b, sizeof b, "Won", "Nominated") == 0 && b[0] == 0);
  // By IMDb id when the TMDB id doesn't match
  assert(premios_linha(v, n, 999, "movie", "tt3076658", b, sizeof b, "Won", "Nominated") == 1);
  // Nothing for this title
  assert(premios_linha(v, n, 42, "movie", "", b, sizeof b, "Won", "Nominated") == 0);
}

// The tag on the poster: the biggest award of the title, a win beating a nomination of the same award
static void selo_do_cartaz(void) {
  Premio v[16]; int n = premios_ler(RESP, v, 16), w = -1, o = -1; char b[32];
  // Creed: Oscar nomination outranks the Golden Globe win
  assert(premios_selo(v, n, 312221, "movie", "", b, sizeof b, &w, &o) == 1 && o == 1 && !strcmp(b, "Oscar") && w == 0);
  assert(premios_selo(v, n, 1405, "tv", "", b, sizeof b, &w, NULL) == 1 && !strcmp(b, "Emmy") && w == 0);
  assert(premios_selo(v, n, 42, "movie", "", b, sizeof b, &w, NULL) == 0 && !b[0]);
  // A Razzie alone never makes a tag
  Premio r[1]; memset(r, 0, sizeof r);
  snprintf(r[0].nome, sizeof r[0].nome, "Golden Raspberry Award for Worst Actor"); r[0].venceu = 1; r[0].tmdb_filme = 7;
  assert(premios_selo(r, 1, 7, "movie", "", b, sizeof b, &w, NULL) == 0);
  // A win of a smaller award still shows when there is nothing bigger
  snprintf(r[0].nome, sizeof r[0].nome, "Golden Globe Award for Best Actor"); r[0].venceu = 1;
  assert(premios_selo(r, 1, 7, "movie", "", b, sizeof b, &w, NULL) == 1 && !strcmp(b, "Golden Globe") && w == 1);
}

// The works' own awards: one question for the page's films and shows by TMDB id
static void endereco_das_obras(void) {
  char u[4000]; long f[3] = { 238, 240, 0 }, t[1] = { 1405 };
  assert(premios_url_obras(u, sizeof u, f, 3, t, 1) > 0);
  assert(strstr(u, "P4947") && strstr(u, "P4983") && strstr(u, "%22238%22") && strstr(u, "%221405%22") && !strchr(u + 52, ' '));
  assert(premios_url_obras(u, sizeof u, f, 2, NULL, 0) > 0 && !strstr(u, "P4983"));
  assert(premios_url_obras(u, sizeof u, NULL, 0, NULL, 0) == 0);
}

static void totais(void) {
  Premio v[16]; int n = premios_ler(RESP, v, 16), w = 0, i = 0;
  premios_contar(v, n, &w, &i);
  // Razzies are not counted as awards; the Walk of Fame star counts as a win
  assert(w == 2 && i == 3);
}

static void endereco(void) {
  char u[2048];
  assert(premios_url(u, sizeof u, 16483) > 0);
  assert(!strncmp(u, "https://query.wikidata.org/sparql?format=json&query=", 52));
  assert(strstr(u, "P4985") && strstr(u, "%2216483%22") && !strchr(u + 52, ' '));
  assert(premios_url(u, sizeof u, 0) == 0);
}

int main(void) {
  le_a_resposta(); resposta_com_espacos(); nomes_curtos(); linha_do_cartaz(); selo_do_cartaz(); endereco_das_obras(); totais(); endereco();
  printf("ok: premios (8 tests)\n");
  return 0;
}
