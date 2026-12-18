// NUVIO CLEAN LEGACY: PALAVROES NAS LEGENDAS (stage 2b; porte de SubtitleProfanity.kt do Nuvio
// Clean). Lista em ingles (radicais: "fuck" pega "fucking") e em arabe (incluindo como as legendas
// arabes escrevem o palavrao em ingles: تباً, اللعنة, عاهرة, وغد), palavras escondidas com
// estrelas ("f***", "sh*t") ou tracos ("f--- off"), "god damn" em duas palavras, e as palavras da
// pessoa. Fronteira de palavra que entende letras arabes (sem motor de regex: um leitor de UTF-8
// letra a letra). Um mudo por palavra: a posicao dela no texto da linha da o tempo dentro da
// linha, 400 ms de folga de cada lado, ao menos 700 ms, nunca fora da linha; linha de ate 2 s
// muda inteira. Testado em tests/cleanpalavras.sh.
#ifndef NV_CLEANPALAVRAS_H
#define NV_CLEANPALAVRAS_H

typedef struct { long ini, fim; const char *texto; } CleanFrase;   // uma linha, ms, UTF-8
typedef struct { long ini_ms, fim_ms; } CleanMudo;

#define CLEAN_PAL_FOLGA_MS 400L
#define CLEAN_PAL_MIN_MS 700L
#define CLEAN_PAL_LINHA_INTEIRA_MS 2000L

// Os trechos a silenciar, ordenados e juntos quando se encostam. `extras`: palavras da pessoa
// separadas por virgula ("" = nenhuma). Devolve quantos.
int clean_palavras_mudos(const CleanFrase *v, int n, const char *extras, CleanMudo *out, int max);
// 1 quando `pos_ms` cai num mudo (com `folga_ms` de cada lado). Busca binaria.
int clean_mudo_em(const CleanMudo *v, int n, long pos_ms, long folga_ms);

// Para cleanancoras.c: letra (qualquer alfabeto) e o proximo ponto de codigo de um texto UTF-8
// (devolve quantos bytes leu; 0 no fim).
#include <stdint.h>
int clean_pal_letra(uint32_t c);
int clean_pal_utf8(const char *s, uint32_t *c);

#endif
