// EXPLORAR: "PARA DESCOBRIR" x "VOCE JA VIU" pelo historico (o dono, 28/12/2026). Um titulo do TMDB (so o
// numero dele, fora das fileiras) visto no Trakt passa para VOCE JA VIU, na abertura e com a tela aberta.
#include "mapa.h"
#include "catalogo.h"
#include "ajustes.h"
#include "dados.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
extern void cat_historico_definir_id(const char *imdb, const char *tipo, int visto);
#define CLIMA 8   // "Rir de nervoso" (Nervous laughter)
static int falhas;
static void confere(const char *o, int ok) { printf("%s: %s\n", ok ? "PASS" : "FALHA", o); if (!ok) falhas++; }
static MapaClimas cl;
static int visto(const char *t) {
  for (int p = 0; p < cl.n; p++) if (cl.c[p].id == CLIMA)
    for (int i = 0; i < cl.c[p].n; i++) if (!strcmp(cl.c[p].itens[i].titulo, t)) return cl.c[p].visto[i];
  return -1;
}
int main(void) {
  static CatItem it[2]; unsigned rev = 0; FILE *f; char cam[600];
  ajustes_iniciar(); dados_iniciar("deploy/app/art"); ajustes_dir(dados_dir());
  snprintf(cam, sizeof cam, "%s/explorar-climas.txt", dados_dir());
  f = fopen(cam, "w"); if (!f) return 2;
  extern const char *desc_tmdb_idioma(void);
  fprintf(f, "NVCLIMA 1\nL\t%s\nM\t%d\t%lld\t3\n", desc_tmdb_idioma(), CLIMA, (long long)time(NULL));
  fprintf(f, "O\t772\tmovie\t1992\t67\t900\tHome Alone 2\tp.jpg\t\t\nO\t496243\tmovie\t2019\t85\t900\tParasite\tp.jpg\t\t\nO\t456\tseries\t1989\t80\t900\tThe Simpsons\tp.jpg\t\t\n");
  fclose(f);
  for (int i = 0; i < 2; i++) { snprintf(it[i].tipo, sizeof it[i].tipo, "movie"); snprintf(it[i].genero, sizeof it[i].genero, "Filme  \xc2\xb7  Com\xc3\xa9" "dia"); snprintf(it[i].poster, sizeof it[i].poster, "x.jpg"); }
  snprintf(it[0].imdb, sizeof it[0].imdb, "tt0000001"); snprintf(it[0].titulo, sizeof it[0].titulo, "Visto da Home"); snprintf(it[1].imdb, sizeof it[1].imdb, "tmdb:55"); it[1].tmdb = 55; snprintf(it[1].titulo, sizeof it[1].titulo, "Da fileira do TMDB");
  cat_definir_tudo(it, 2, NULL, 0);
  cat_historico_apelido(772, "movie", "tt0104431"); cat_historico_definir_id("tt0104431", "movie", 1);   // o Trakt, antes
  cat_historico_definir_id("tt0000001", "movie", 1);
  cat_historico_apelido(456, "movie", "tt0999999"); cat_historico_definir_id("tt0999999", "movie", 1);    // outro 456: filme, nao a serie
  mapa_climas_pedir();
  for (int i = 0; i < 100; i++) { mapa_climas_copiar(&cl, &rev); if (visto("Parasite") >= 0) break; SDL_Delay(20); }
  confere("the film from TMDB that was watched is under Already watched", visto("Home Alone 2") == 1);
  confere("a film from the Home rows too", visto("Visto da Home") == 1);
  confere("not watched stays under To discover", visto("Parasite") == 0);
  confere("a film with the show's number does not mark the show", visto("The Simpsons") == 0);
  confere("nothing new: nothing published again", !mapa_climas_conferir() && !mapa_climas_copiar(&cl, &rev));
  cat_historico_apelido(496243, "movie", "tt6751668"); cat_historico_definir_id("tt6751668", "movie", 1);
  cat_historico_definir_id("tmdb:55", "movie", 1);
  confere("the history that arrives later is noticed", mapa_climas_conferir() && mapa_climas_copiar(&cl, &rev));
  confere("... and moves the film", visto("Parasite") == 1 && visto("Da fileira do TMDB") == 1);
  return falhas ? 1 : 0;
}
