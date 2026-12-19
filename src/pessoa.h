// Ficha de uma PESSOA do elenco e a filmografia dela.
//
// E o `openCastDetail` do app web (metaDetailsScreen.js:6165), que abre a tela
// castDetailScreen com /person/<id>?append_to_response=combined_credits do
// TMDB. O port mostrava o elenco e parava ali: clicar num rosto nao levava a
// lugar nenhum.
#ifndef NV_PESSOA_H
#define NV_PESSOA_H

#define PES_MAX 48   // titulos na filmografia (eram 24: os classicos mais populares tiravam os recentes)

// Pede a ficha de `tmdbId`. Nao bloqueia. Reuses a completed matching id.
// Com `tmdbId` 0, chame pessoa_contexto_titulo antes: resolve pelo TMDB
// (creditos deste titulo, depois /search/person pelo nome exato).
void pessoa_pedir(long tmdbId, const char *nomeConhecido, const char *foto);
void pessoa_contexto_titulo(const char *imdb, const char *tipo);

// 1 quando ja ha o que desenhar.
int  pessoa_pronta(void);
// Latest request failed; selecting the person again retries it.
int pessoa_falhou(void);
const char *pessoa_nome(void);
const char *pessoa_foto(void);
const char *pessoa_bio(void);
// "Atuacao", "Direcao"... o known_for_department do TMDB, traduzido.
const char *pessoa_area(void);

// Filmografia, ja ordenada por popularidade (a mesma ordem do web).
// O id do TMDB da pessoa aberta (0 = nenhuma ou ainda resolvendo pelo nome).
long pessoa_id(void);
int  pessoa_n_creditos(void);
const char *pessoa_credito_titulo(int i);
const char *pessoa_credito_papel(int i);
const char *pessoa_credito_ano(int i);
const char *pessoa_credito_poster(int i);
// IMDb id do titulo, quando o TMDB informa; vazio quando nao. Sem ele nao ha
// como abrir a pagina do titulo, entao o cartao fica so como informacao.
const char *pessoa_credito_imdb(int i);
// Id do titulo no TMDB e "movie"/"tv". O credito de combined_credits NAO traz
// imdb_id; e por estes dois que se chega ao id que o Cinemeta entende.
long pessoa_credito_tmdb(int i);
const char *pessoa_credito_tipo(int i);
// Nota do TMDB x10 (74 = 7,4); 0 quando ha menos de 20 votos.
int pessoa_credito_nota(int i);
// Premios do Wikidata (premios.h): a linha do credito i ("Won: Oscar · Nominated: BAFTA"), 1 quando ha;
// e os totais da pessoa (1 quando ja chegaram e ha algum).
#include <stddef.h>
int pessoa_premios_linha(int i, char *dst, size_t tam, const char *venceu, const char *indicado);
// The tag on a credit's poster: the biggest award ("Oscar") of the person or of the work itself, and
// whether it was won (premios_selo).
int pessoa_premios_selo(int i, char *dst, size_t tam, int *venceu, int *outros);   // outros: other awards (+N)
int pessoa_premios_total(int *venceu, int *indicado);

#endif
