// NUVIO CLEAN LEGACY (01/01/2027: S2E13 was followed by S3E13). The chosen season is a number, not a place in the
// season list: when the list changes with the show page open, the focused episode stays the same.
#include "dados.h"
#include "rede.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int rede_pedir(const RedePedido *p, RedeResposta *r) { (void)p; memset(r, 0, sizeof *r); r->erro = REDE_INDISPONIVEL; return 0; }
#include "../src/detail.c"
#undef EP_ROW
static Uint32 relogio = 1000;
static int falhas;
static CatItem show;
static void quadros(int n) { while (n--) { detail_atualizar(1 / 60.f, relogio); relogio += 16; } }
static void tecla(int k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = k; detail_evento(&e);
  e.type = SDL_KEYUP; detail_evento(&e); quadros(3);
}
static void confere(const char *caso, int t, int e) {
  int a = -1, b = -1; detail_ep_foco(&a, &b);
  int ok = a == t && b == e; if (!ok) falhas++;
  printf("%s %s: S%dE%d\n", ok ? "ok  " : "FAIL", caso, a, b); fflush(stdout);
}
static void temporadas(const int *t, int n) {
  CatItem d = show; memset(d.temporadas, 0, sizeof d.temporadas);
  memcpy(d.temporadas, t, sizeof(int) * (size_t)n); d.nTemporadas = n; cat_atualizar_item(0, &d);
}
int main(void) {
  static const int Q[] = {10, 13, 13, 10, 10, 10}, TODAS[] = {1, 2, 3, 4, 5, 6, 0}, SEM1[] = {2, 3, 4, 5, 6, 0},
                   SEM2[] = {1, 3, 4, 5, 6, 0};
  static CatEp v[90]; int n = 0, s, i;
  SDL_Init(SDL_INIT_TIMER); SDL_Delay(1); dados_iniciar("");
  strcpy(show.tipo, "series"); strcpy(show.titulo, "Show"); strcpy(show.imdb, "tt0005834");
  memcpy(show.temporadas, TODAS, sizeof TODAS); show.nTemporadas = 7;
  show.temporada = 2; show.episodio = 13; show.progresso = 55;
  cat_definir_tudo(&show, 1, NULL, 0);
  for (s = 0; s < 6; s++) for (i = 1; i <= Q[s]; i++) {
    v[n].temporada = s + 1; v[n++].episodio = i; vistoep_definir(show.imdb, s + 1, i, s == 0 || (s == 1 && i < 13));
  }
  cat_definir_episodios(0, v, n);
  HomeItem h = {0}; detail_abrir(&h); quadros(90);
  confere("opened", 2, 13);
  tecla(SDLK_DOWN); tecla(SDLK_DOWN); confere("on the episode card", 2, 13);
  temporadas(SEM1, 6); quadros(3); confere("a season left the list", 2, 13);
  temporadas(TODAS, 7); tecla(SDLK_F1); confere("it came back, before a frame", 2, 13);
  temporadas(SEM1, 6); tecla(SDLK_RIGHT); confere("right goes to the next season", 3, 1);
  temporadas(TODAS, 7); quadros(3); confere("and stays there", 3, 1);
  tecla(SDLK_LEFT); confere("left comes back", 2, 13);
  cat_aplicar_progresso(0, 3733, 3885, 2, 13); vistoep_definir(show.imdb, 2, 13, 1); quadros(3);
  tecla(SDLK_UP); confere("finished: the page offers the next", 3, 1);
  temporadas(SEM2, 6); quadros(3);   // the chosen season itself left: no crash, a real episode
  printf(falhas ? "FAIL: %d\n" : "temporada_lista: all ok\n", falhas); fflush(stdout);
  _exit(falhas ? 1 : 0);   // worker threads may still run
}
