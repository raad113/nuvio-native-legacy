// NUVIO CLEAN LEGACY: O ATRASO POSTO A MAO E DAQUELE VIDEO (o dono, 31/12/2026: 3,4 s postos num episodio cuja
// legenda nao sincronizou ficavam gravados, atrasavam todo video seguinte e somavam-se ao AutoSync).
// Regra pura, testada em tests/legatraso.c.
//   - outro titulo ou episodio comeca sem ele;
//   - o AutoSync, quando acerta a legenda, o substitui (o que a pessoa mexer depois continua valendo);
//   - menos de meio segundo fica: e o acerto fino do aparelho (som por uma barra, por exemplo);
//   - o que foi posto em Ajustes fica: ali a pessoa o escolhe para o aparelho inteiro.
#ifndef NV_LEGATRASO_H
#define NV_LEGATRASO_H
#include <stdlib.h>
#define LEGATRASO_FINO 500
#define LEGATRASO_AJUSTES (-1)   // `de`: posto em Ajustes. 0 = arquivo antigo, sem dono conhecido.

// Quem o pos: titulo (so a parte antes do ':'), temporada e episodio. Sempre > 0.
static inline int legatraso_dono(const char *imdb, int t, int e) {
  unsigned h = 2166136261u;
  for (; imdb && *imdb && *imdb != ':'; imdb++) h = (h ^ (unsigned char)*imdb) * 16777619u;
  h = (h ^ (unsigned)(t + 1)) * 16777619u;
  h = (h ^ (unsigned)(e + 1)) * 16777619u;
  return (int)(h & 0x7ffffffeu) + 1;
}
static inline int legatraso_ao_abrir(int ms, int de, int dono) {
  return abs(ms) >= LEGATRASO_FINO && de != LEGATRASO_AJUSTES && de != dono ? 0 : ms;
}
static inline int legatraso_ao_sincronizar(int ms, int de) {
  return abs(ms) >= LEGATRASO_FINO && de != LEGATRASO_AJUSTES ? 0 : ms;
}
#endif
