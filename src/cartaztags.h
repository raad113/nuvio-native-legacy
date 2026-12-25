#ifndef NV_CARTAZTAGS_H
#define NV_CARTAZTAGS_H
// Nuvio Clean Legacy: the tags of a poster of the viewer's library, the same on the Home's Library row and on the
// Library screen (the owner, 25/12/2026: "this is the library and no tags here?"): the award band on top, the
// release band ("Digital · 15 Jan", "In cinemas · 6 Feb") under it; on a BetterPosters picture only the release
// tag, where Settings puts it. `biblioteca` = a library poster: awards, and "In cinemas" for a film in cinemas with
// no digital date yet (25/12/2026); other rows get only the dated release band. `arte` is the picture drawn, `r`/`raio` the card as drawn (enlarged when focused).
#include <stdio.h>
#include "badges.h"
#include "catalogo.h"
#include "idioma.h"
#include "premioslib.h"
static inline void cartaztags_desenhar(GfxRect r, float raio, const char *arte, const CatItem *ci,
                                       int biblioteca, int vistoSelo, float a) {
  float hp = 0.0f;
  if (!ci) return;
  if (badges_poster_betterposters(arte, ci->origem, ci->poster)) {   // their own tag stays on top
    badges_faixa_lancamento_bp(r, raio, ci->imdb, ci->tipo, a);
    return;
  }
  if (biblioteca) {
    char nome[32]; int venceu = 0, outros = 0;
    if (premioslib_selo(ci->imdb, ci->tipo, nome, sizeof nome, &venceu, &outros)) {
      char base[48], rot[64];
      snprintf(base, sizeof base, i18n(venceu ? "%s · vencedor" : "%s · indicado"), nome);
      if (outros > 0) snprintf(rot, sizeof rot, "%s +%d", base, outros); else snprintf(rot, sizeof rot, "%s", base);
      hp = badges_faixa_topo(r, raio, 0.0f, rot, venceu ? 236 / 255.0f : 0.09f, venceu ? 196 / 255.0f : 0.42f,
                             venceu ? 92 / 255.0f : 0.40f, venceu, vistoSelo, a);
    }
  }
  if (biblioteca) badges_faixa_lancamento_cinema(r, raio, hp, ci->imdb, ci->tipo, vistoSelo && hp <= 0.0f, a);
  else badges_faixa_lancamento(r, raio, hp, ci->imdb, ci->tipo, vistoSelo && hp <= 0.0f, a);
}
#endif
