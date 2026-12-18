// NUVIO CLEAN LEGACY: CENAS PELO DIALOGO (stage 2b; porte de CleanStreamAnchors.kt do Nuvio Clean).
// Cena importada sem impressao de tempo (VideoSkip): os dados dizem o palavrao falado perto dela
// ("ancoras", {"t":238630,"text":"What the h*ll?"}). A mesma palavra esta na legenda inglesa. Uma
// palavra cabe em muitas linhas; uma serie delas nos seus intervalos so cabe numa medida: o
// deslocamento (e a velocidade) que mais ancoras aceitam juntas leva o tempo dos dados ao da
// legenda. Primeiro uma reta para o filme inteiro; perto de uma cena que discorda dela, o melhor
// deslocamento das ancoras em volta (15, depois 40 minutos). Pouca concordancia = nada (0).
// Sem estado do player: testado em tests/cleanancoras.sh. Linhas como CleanFrase (cleanpalavras.h).
#ifndef NV_CLEANANCORAS_H
#define NV_CLEANANCORAS_H
#include "cleanalinhar.h"
#include "cleanpalavras.h"

typedef struct { long t_ms; char texto[160]; } CleanAncora;
typedef struct CleanAncMatch CleanAncMatch;

// As ancoras da resposta de /api/skips ("anchors":[{"t":..,"text":..}]). Devolve quantas.
int clean_ancoras_extrair(const char *json, CleanAncora *out, int max);
// Liga cada ancora as linhas da legenda que a contem (ate 25 min de distancia). Nunca NULL
// quando ha memoria; sem pares, transf devolve 0.
CleanAncMatch *clean_ancoras_casar(const CleanAncora *a, int na, const CleanFrase *v, int n);
int clean_ancoras_pares(const CleanAncMatch *m);
// Onde o tempo `t_ms` dos dados cai na legenda: 1 e *out, ou 0 quando o dialogo nao diz.
int clean_ancoras_transf(CleanAncMatch *m, long t_ms, CleanTransf *out);
void clean_ancoras_liberar(CleanAncMatch *m);

#endif
