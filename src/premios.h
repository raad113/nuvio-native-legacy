// NUVIO CLEAN LEGACY: PREMIOS E INDICACOES NA PAGINA DE UMA PESSOA (dono, 19/12/2026).
//
// O TMDB nao tem premios; o Wikidata (a base livre por tras da Wikipedia) tem, com o trabalho
// a que cada um se refere. Uma consulta SPARQL pelo id da pessoa no TMDB (P4985) traz os
// premios recebidos (P166) e as indicacoes (P1411), com "pelo trabalho" (P1686) e os ids do
// trabalho no TMDB (filme P4947, serie P4983) e no IMDb (P345). Tudo aqui e puro: testes em
// tests/premios.sh.
#ifndef NV_PREMIOS_H
#define NV_PREMIOS_H
#include <stddef.h>

typedef struct {
  char nome[96];       // o rotulo do premio no Wikidata ("Academy Award for Best Actor")
  int venceu;          // 1 recebido, 0 indicado
  long tmdb_filme;     // o trabalho no TMDB (0 = sem trabalho ou sem id)
  long tmdb_serie;
  char imdb[16];
  int ano;             // 0 = sem data
} Premio;

// O endereco da consulta para a pessoa `tmdbPessoa` (0 = nenhum). Devolve o tamanho, 0 se nao cabe.
int  premios_url(char *dst, size_t n, long tmdbPessoa);
// The awards of the WORKS themselves (Best Picture is the film's, not the director's): the films
// and shows of a page by their TMDB ids, same answer shape as premios_url. 0 if nothing fits.
int  premios_url_obras(char *dst, size_t n, const long *filmes, int nf, const long *series, int ns);
// Le a resposta SPARQL JSON; linhas repetidas ficam uma vez. Quantos, ou -1 se nao e JSON.
int  premios_ler(const char *json, Premio *out, int max);
// O nome curto para a linha do cartaz: "Oscar", "Golden Globe", "BAFTA", "Emmy", "Razzie"...
void premios_curto(const char *rotulo, char *dst, size_t n);
// A linha de um credito ("Won: Golden Globe · Nominated: Oscar"), casado pelo id do TMDB do tipo
// certo ("movie"/"tv") ou pelo IMDb. Devolve 1 quando ha alguma coisa (dst "" quando nao).
int  premios_linha(const Premio *v, int n, long tmdb, const char *tipo, const char *imdb,
                   char *dst, size_t tam, const char *txtVenceu, const char *txtIndicado);
// The tag on a credit's poster ("Oscar" + won/nominated): the most important award of that title,
// in the order Oscar, Golden Globe, BAFTA, Emmy, Palme d'Or, Venice, Berlinale, SAG, Critics'
// Choice, then any other; a win beats a nomination of the same award. Razzies never. 1 when found.
// *outros (may be NULL): how many other different awards the title has besides the one shown.
int  premios_selo(const Premio *v, int n, long tmdb, const char *tipo, const char *imdb,
                  char *dst, size_t tam, int *venceu, int *outros);
// Totais para a ficha: recebidos e indicacoes (o Razzie, "pior do ano", nao conta).
void premios_contar(const Premio *v, int n, int *venceu, int *indicado);
#endif
