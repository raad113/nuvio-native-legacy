// #667: resume must wait for a source pick even when a binge group is saved.
#define SDL_MAIN_HANDLED
#define sessao_logada fixture_logged_in
#define desc_sessao_aberta fixture_discovery_open
#include "../src/app.c"
int fixture_logged_in(void) { return 1; }
int fixture_discovery_open(void) { return 1; }
#include "dados.h"
#include <assert.h>
#include <stdlib.h>

void player_teste_pedir_fontes(void);
static void pedirFolhaTeste(void) { player_teste_pedir_fontes(); }

int main(int argc, char **argv) {
  assert(argc == 2);
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  dados_iniciar(getenv("NUVIO_DADOS"));
  ajustes_dir(getenv("NUVIO_DADOS"));
  assert(ajustes_fonte_manual() == (argv[1][0] == '1'));
  CatItem c = {0};
  strcpy(c.tipo, "series"); strcpy(c.titulo, "Resume fixture");
  strcpy(c.imdb, "tt0000667");
  c.temporada = 1; c.episodio = 7; c.progresso = 35;
  cat_definir(&c, 1);
  Stream s[2] = {0};
  for (int i = 0; i < 2; i++) {
    strcpy(s[i].provedor, "Fixture");
    snprintf(s[i].url, sizeof s[i].url, "https://example.invalid/%d.mp4", i);
    strcpy(s[i].rotulo, "1080p"); s[i].altura = 1080; s[i].mp4 = 1;
    snprintf(s[i].bingeGroup, sizeof s[i].bingeGroup, "group%d", i);
  }
  stream_definir_lista(s, 2);
  assert(fontepref_guardar(c.imdb, stream_item(1)));
  player_abrir(0, NULL); player_definir_episodio(1, 7);
  tela = TELA_HOME;
  perfilSessaoAplicada = perfis_sessao_geracao();
  aguardandoFonte = 1;
  app_atualizar(0, SDL_GetTicks());
  assert(stream_preferida() == 1);
  if (ajustes_fonte_manual()) {
    assert(stream_folha_aberta() && folhaParaTocar);
    assert(aguardandoFonte == 0 && fonteEscolhida == -2);
    // Opening the sheet alone must not choose. Enter picks the saved source.
    int pick = -1;
    assert(!stream_folha_escolheu(&pick));
    SDL_Event e = {0}; e.type = SDL_KEYDOWN;
    // At the first source row, Up moves into the header; Down returns to it.
    e.key.keysym.sym = SDLK_UP; stream_folha_evento(&e);
    e.key.keysym.sym = SDLK_DOWN; stream_folha_evento(&e);
    e.key.keysym.sym = SDLK_RETURN;
    stream_folha_evento(&e);
    assert(stream_folha_escolheu(&pick) && pick == 1);
    puts("PASS: manual resume opens sheet, waits, focuses saved source");
    // Nuvio Clean Legacy: Back on the sheet leaves the film, at the first press; after a failed source too.
    SDL_Event v = {0}; v.type = SDL_KEYDOWN; v.key.keysym.sym = SDLK_AC_BACK;
    for (int falhou = 0; falhou < 2; falhou++) {
      player_encerrar(); aguardandoFonte = 0; folhaParaTocar = 0;
      player_abrir(0, NULL); player_definir_episodio(1, 7);
      if (falhou) { player_erro_fonte(); player_voltar_a_esperar(); pedirFolhaTeste(); }
      else { stream_definir_lista(s, 2); aguardandoFonte = 1; }
      app_atualizar(0, SDL_GetTicks());
      assert(stream_folha_aberta() && folhaParaTocar && !player_quer_sair());
      app_evento(&v);
      v.type = SDL_KEYUP; app_evento(&v); v.type = SDL_KEYDOWN;
      assert(!stream_folha_aberta());
      app_atualizar(0, SDL_GetTicks());
      assert(!folhaParaTocar && !stream_folha_aberta() && (player_quer_sair() || !player_aberto()));
      printf("PASS: one Back on the sources list leaves the film (%s)\n", falhou ? "after a failed source" : "first choice");
    }
  } else {
    assert(!stream_folha_aberta());
    assert(aguardandoFonte == 2);
    puts("PASS: automatic resume retains automatic source routing");
  }
  return 0;
}
