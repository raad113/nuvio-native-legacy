// Settings > Accounts > "Trakt connection": asks Trakt and says connected (with the name), refused, no answer or
// not connected (owner, 31 Dec 2026).   Linux only (ld --wrap):   bash tests/traktconfere.sh [picture.png]
#include "../src/ajustes.c"
#define main shot_main
#include "ajustes_shot.c"
#undef main
static int resposta = 200, pedidos;
char *__wrap_rede_baixar_st_retry(const char *u, int s, const char *const *c, int *st, int *retry) {
  (void)s; (void)c; if (retry) *retry = 0;
  if (!strstr(u, "users/settings")) { *st = 404; return NULL; }
  pedidos++; *st = resposta;
  return resposta == 200 ? strdup("{\"user\":{\"username\":\"filmfan\",\"private\":false},\"account\":{}}") : resposta == 401 ? strdup("{}") : NULL;
}
static const char *conferido(void) {
  tkConfIniciar();
  for (int i = 0; i < 400 && tkConf != 2; i++) { tkConfPasso(0, SDL_GetTicks()); SDL_Delay(5); }
  assert(tkConf == 2); return textoValor(AJ_TRAKT_CONFERE);
}
int main(int argc, char **argv) {
  SDL_Window *win;
  dados_iniciar("deploy/app/art");
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0); IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  win = SDL_CreateWindow("t", 0, 0, 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
  if (!win || !SDL_GL_CreateContext(win)) { printf("no GL: %s (%s)\n", SDL_GetError(), SDL_GetCurrentVideoDriver()); return 1; }
  glViewport(0, 0, 1920, 1080); gfx_tamanho_alvo(1920, 1080);
  assert(gfx_iniciar() && txt_iniciar("deploy/app", 1)); tex_iniciar(64); gfx_icones_dir("deploy/app/art"); ajustes_recursos("deploy/app/art");
  ajustes_iniciar(); setenv("NUVIO_SHOT_IDIOMA", "1", 1); assert(ajustes_teste_quadro("contas"));
  assert(!strcmp(conferido(), "Not connected on this TV") && !pedidos);
  assert(trakt_definir("TOKEN", "client"));
  tkConfPasso(0, SDL_GetTicks()); assert(tkConf == 0);       // another credential: the old answer is dropped
  tkConfPasso(1, SDL_GetTicks()); assert(tkConf != 0);       // and the row checks by itself when focused
  assert(!strcmp(conferido(), "Connected: filmfan") && ajEstadoLigado(AJ_TRAKT_CONFERE));
  focarOpcao(AJ_TRAKT_CONFERE);
  if (argc > 1) captura(argv[1], win);
  resposta = 0;   assert(strstr(conferido(), "didn't answer"));
  resposta = 401; assert(strstr(conferido(), "Expired") || strstr(textoValor(AJ_TRAKT_CONFERE), "renewing"));
  printf("ok: traktconfere\n"); fflush(stdout); _exit(0);
}
