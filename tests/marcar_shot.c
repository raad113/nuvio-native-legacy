// Nuvio Clean Legacy: marking a missed scene, with the shield button and by holding OK (the owner, 25/12/2026:
// "holding ok is not working as it should"). Real player keys; also captures of the controls and the red tag.
//   bash tests/marcar_shot.sh <dir>
#define _GNU_SOURCE
#include "catalogo.h"
#include "nvtmp.h"
#include "player.h"
#include "ajustes.h"
#include "faixas.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "episodios.h"
#include "streams.h"
#include "plrilha.h"
#include "video.h"
#include "addons.h"
#include "legenda.h"
#include "legenda2.h"
#include "legendasui.h"
#include "linguas.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include "idiomacod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static GLuint fbo, fboTex;
static int LW = 1920, LH = 1080;
static const char *saida;
static unsigned char quadro[1920 * 1080 * 3];

static unsigned char rgba[1920 * 1080 * 4];
static void ler(void) {   // GLES only guarantees RGBA reads
  glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, LW, LH, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  for (int i = 0; i < LW * LH; i++) { quadro[i * 3] = rgba[i * 4]; quadro[i * 3 + 1] = rgba[i * 4 + 1]; quadro[i * 3 + 2] = rgba[i * 4 + 2]; }
}
static void salvar(const char *id) {
  SDL_Surface *s = SDL_CreateRGBSurface(0, LW, LH, 24, 0xff, 0xff00, 0xff0000, 0);
  char nome[700];
  int y;
  ler();
  for (y = 0; y < LH; y++)
    memcpy((unsigned char *)s->pixels + y * s->pitch, quadro + (size_t)(LH - 1 - y) * LW * 3, (size_t)LW * 3);
  snprintf(nome, sizeof nome, "%s/%s.bmp", saida, id);
  assert(SDL_SaveBMP(s, nome) == 0);
  SDL_FreeSurface(s);
  fprintf(stderr, "captura: %s\n", nome);
}
// Near-white pixels in a screen rectangle (top-left origin), from the last read.
static int brancos(int x0, int y0, int x1, int y1) {
  int x, y, n = 0;
  for (y = y0; y < y1; y++)
    for (x = x0; x < x1; x++) {
      const unsigned char *p = quadro + ((size_t)(LH - 1 - y) * LW + x) * 3;
      if (p[0] > 235 && p[1] > 235 && p[2] > 235) n++;
    }
  return n;
}

static Uint32 relogio = 100000;
static void quadros(int n) {
  int i;
  for (i = 0; i < n; i++) {
    relogio += 16;
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(8);
    player_atualizar(1.f / 60, relogio);
    episodios_atualizar(1.f / 60);
    stream_folha_atualizar(1.f / 60, relogio); faixas_atualizar(1.f / 60, relogio);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, LW, LH);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    player_desenhar(relogio);
    episodios_desenhar();
    stream_folha_desenhar(relogio);
    faixas_desenhar(relogio);
    plrilha_desenhar(relogio);
    SDL_Delay(1);
  }
}
static void tecla(SDL_Keycode k) {
  SDL_Event ev; memset(&ev, 0, sizeof ev);
  ev.type = SDL_KEYDOWN; ev.key.keysym.sym = k; faixas_evento(&ev);
  ev.type = SDL_KEYUP; faixas_evento(&ev);
  quadros(3);
}

static void faixa(VideoFaixa *f, int numero, const char *rot, const char *idioma, const char *codec, int letreiro) {
  memset(f, 0, sizeof *f);
  f->numero = numero; f->ordinalMkv = -1; f->letreiro = letreiro;
  snprintf(f->rotulo, sizeof f->rotulo, "%s", rot);
  snprintf(f->idioma, sizeof f->idioma, "%s", idioma);
  snprintf(f->codec, sizeof f->codec, "%s", codec);
}
static void addon(Legenda *l, const char *idioma, const char *nome, const char *prov, const char *arquivo, const char *url) {
  memset(l, 0, sizeof *l);
  snprintf(l->idioma, sizeof l->idioma, "%s", idioma);
  snprintf(l->provedor, sizeof l->provedor, "%s", prov);
  snprintf(l->arquivo, sizeof l->arquivo, "%s", arquivo);
  snprintf(l->url, sizeof l->url, "%s", url);
  snprintf(l->rotulo, sizeof l->rotulo, "%s%s%.36s", nome, arquivo[0] ? "  \xc2\xb7  " : "", arquivo);
}

static const char *SRT_EN =
  "1\n00:00:08,000 --> 00:00:30,000\nWe never planned to come back here.\nNot after what happened in the valley.\n\n";
static int baixar(const char *url, long maxBytes, unsigned prazoMs,
                  int (*parar)(void *), void *u, char **corpo, long *n) {
  (void)url; (void)maxBytes; (void)prazoMs; (void)parar; (void)u;
  *n = (long)strlen(SRT_EN);
  *corpo = malloc((size_t)*n + 1);
  memcpy(*corpo, SRT_EN, (size_t)*n + 1);
  return 0;
}

static double simPos = 12.0;
static void estado(int controles) {
  VideoSimulacao v;
  memset(&v, 0, sizeof v);
  v.largura = 3840; v.altura = 2160; v.pronto = 1; v.pos = simPos; v.duracao = 3360.0;
  v.nAudio = 1;
  faixa(&v.audio[0], 1, "Ingl\xc3\xaas  \xc2\xb7  E-AC3 \xc2\xb7 5.1", "en", "", 0);
  v.nLeg = 7; v.legAtual = -1;
  // #287: full + forced + signs of the same language, and an SDH one: the
  // simple list says which is which next to "Embutida".
  faixa(&v.leg[0], 3, "Portugu\xc3\xaas (Brasil)", "pt", "S_TEXT/UTF8", 0);
  faixa(&v.leg[1], 4, "Portugu\xc3\xaas  \xc2\xb7  For\xc3\xa7" "ada", "pt", "S_TEXT/UTF8", 1);
  v.leg[1].tipoLeg = LING_LEG_FORCADA;
  faixa(&v.leg[2], 5, "Portugu\xc3\xaas  \xc2\xb7  Signs & Songs", "pt", "S_TEXT/ASS", 1);
  v.leg[2].tipoLeg = LING_LEG_LETREIROS;
  faixa(&v.leg[3], 6, "English  \xc2\xb7  English SDH", "en", "S_TEXT/UTF8", 0);
  v.leg[3].tipoLeg = LING_LEG_SDH;
  faixa(&v.leg[4], 7, "Espa\xc3\xb1ol", "es", "S_HDMV/PGS", 0);
  // #511: anime-style tracks of one language told apart by their names.
  faixa(&v.leg[5], 8, "English  \xc2\xb7  Full", "en", "S_TEXT/ASS", 0);
  faixa(&v.leg[6], 9, "English  \xc2\xb7  Full w/ honorifics", "en", "S_TEXT/ASS", 0);
  video_simular(&v);
  player_shot_estado(relogio, (float)simPos, 3360.0f, 1, 0, 0, 0);
  if (!controles) player_shot_esconder();
}


extern void player_shot_marca(int cartaoIa);
extern int player_shot_tocando(void), player_shot_ed_pendente(void);
extern void player_shot_ia_cenas(const long (*t)[2], int n, int aberta);
extern int ajustes_shot_valor(const char *chave, int v);
extern int player_shot_marcando(long *ini), player_shot_cartao_ia(void), player_shot_marca_botao(void), player_shot_controles(void);
static void tecladoEv(int tipo, SDL_Keycode k, int rep) {
  SDL_Event ev; memset(&ev, 0, sizeof ev); ev.type = tipo; ev.key.keysym.sym = k; ev.key.repeat = rep; player_evento(&ev);
}
static void toque(SDL_Keycode k) { tecladoEv(SDL_KEYDOWN, k, 0); tecladoEv(SDL_KEYUP, k, 0); }
static void segurar(void) {   // like the TV: the first press, then repeats every 50 ms
  tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 0);
  for (int i = 0; i < 17; i++) { SDL_Delay(50); tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 1); }
  tecladoEv(SDL_KEYUP, SDLK_RETURN, 0);
}
int main(int argc, char **argv) {
  Legenda add[1];
  saida = argc > 1 ? argv[1] : "/tmp";
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_Window *w = SDL_CreateWindow("Nuvio: cobertura", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN); assert(w);
  SDL_GLContext gl = SDL_GL_CreateContext(w); assert(gl); SDL_GL_SetSwapInterval(0);
  glGenTextures(1, &fboTex); glBindTexture(GL_TEXTURE_2D, fboTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, LW, LH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTex, 0);
  assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glViewport(0, 0, LW, LH); gfx_tamanho_alvo(LW, LH); assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1)); tex_iniciar(64);
  gfx_icones_dir("deploy/app/art");
  ajustes_dir(getenv("NUVIO_DADOS"));
  ajustes_iniciar();
  { CatItem c; memset(&c, 0, sizeof c);
    snprintf(c.tipo, sizeof c.tipo, "movie");
    snprintf(c.titulo, sizeof c.titulo, "A Noite dos Espelhos");
    snprintf(c.backdrop, sizeof c.backdrop, "deploy/app/art/19.jpg");
    cat_definir(&c, 1); }
  player_abrir(0, NULL);
  player_erro_fonte(); player_limpar_erro_fonte();
  player_shot_video(1);
  long ini; int esc = player_shot_marca_botao();
  (void)tecla; (void)addon; (void)baixar; (void)brancos;
  // 1. controls hidden: hold OK, then OK ends
  estado(0); player_shot_marca(0); segurar();
  assert(player_shot_marcando(&ini) == 1 && ini == 12000 && !player_shot_controles());
  quadros(20); salvar("marcando");
  toque(SDLK_ESCAPE); assert(player_shot_marcando(NULL) == 0);
  puts("ok  controls hidden: holding OK starts, Back cancels");
  // 2. controls on screen, focus on Play
  estado(1); player_shot_marca(0); player_shot_foco(0, 0); segurar();
  assert(player_shot_marcando(&ini) == 1 && !player_shot_controles()); toque(SDLK_ESCAPE);
  estado(1); player_shot_marca(0); player_shot_foco(0, 1); segurar();
  assert(player_shot_marcando(NULL) == 1); toque(SDLK_ESCAPE);
  puts("ok  controls on screen: holding OK on Play or on the bar starts");
  // 3. the AI card: held = mark, short press = the card's own button
  estado(0); player_shot_marca(1); segurar();
  assert(player_shot_marcando(NULL) == 1); toque(SDLK_ESCAPE);
  estado(0); player_shot_marca(1); tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 0);
  assert(player_shot_cartao_ia()); tecladoEv(SDL_KEYUP, SDLK_RETURN, 0);
  assert(!player_shot_cartao_ia() && player_shot_marcando(NULL) == 0);
  puts("ok  AI card: a hold marks, a short press still presses the card");
  // 4. the shield button: from where the controls came up; its key held down doesn't end it
  estado(1); player_shot_marca(0); player_shot_foco(esc, 0); quadros(30); salvar("escudo");
  player_shot_estado(relogio, 16.0f, 3360.0f, 1, esc, 0, 0);
  tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 0); tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 1); tecladoEv(SDL_KEYUP, SDLK_RETURN, 0);
  assert(player_shot_marcando(&ini) == 1 && ini >= 11900 && ini <= 12600 && !player_shot_controles());
  toque(SDLK_RETURN); assert(player_shot_marcando(NULL) == 2);
  puts("ok  shield button: starts where the controls came up, OK ends it");
  quadros(5); salvar("escolha");
  toque(SDLK_ESCAPE); assert(player_shot_marcando(NULL) == 0);
  // 5. after a jump: from where it is now
  estado(1); player_shot_marca(0); player_shot_estado(relogio, 300.0f, 3360.0f, 1, esc, 0, 0); toque(SDLK_RETURN);
  assert(player_shot_marcando(&ini) == 1 && ini == 300000); toque(SDLK_ESCAPE);
  // 6. "when holding ok it stops and get back" (25/12/2026): the film never stops while OK is held, and a
  // short press pauses / resumes when it is let go
  for (int c = 0; c < 2; c++) {
    estado(c); player_shot_marca(0); if (c) player_shot_foco(0, 0);
    assert(player_shot_tocando());
    tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 0); assert(player_shot_tocando());
    for (int i = 0; i < 14; i++) { SDL_Delay(50); tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 1); assert(player_shot_tocando()); }
    assert(player_shot_marcando(NULL) == 1);
    // the same press seen as a new one (some remotes) doesn't end the mark
    tecladoEv(SDL_KEYDOWN, SDLK_RETURN, 0); assert(player_shot_marcando(NULL) == 1 && player_shot_tocando());
    tecladoEv(SDL_KEYUP, SDLK_RETURN, 0); assert(player_shot_marcando(NULL) == 1 && player_shot_tocando());
    toque(SDLK_ESCAPE);
    estado(c); player_shot_marca(0); if (c) player_shot_foco(0, 0);
    toque(SDLK_RETURN); assert(!player_shot_tocando() && player_shot_controles());
    toque(SDLK_RETURN); assert(player_shot_tocando());
    // the first press after a mark ends it at once
    estado(c); player_shot_marca(0); if (c) player_shot_foco(0, 0); segurar();
    player_shot_estado(relogio, 20.0f, 3360.0f, 1, 0, 0, 0); toque(SDLK_RETURN); assert(player_shot_marcando(NULL) == 2); toque(SDLK_ESCAPE);
  }
  puts("ok  holding OK never stops the film; a short press still pauses");
  // 7. the AI card's times (25/12/2026): 5 s before, during, end not known, after; the marks on the bar
  { const long t[3][2] = { { 1040000, 1052000 }, { 2092000, 2101000 }, { 2700000, 2712000 } };
    static const struct { const char *nome; double pos; int ctl, aberta, n; } Q[6] = {
      { "tempos-longe", 2080.0, 0, 0, 3 }, { "tempos-antes", 2087.2, 0, 0, 3 }, { "tempos-durante", 2097.0, 0, 0, 3 },
      { "tempos-aberta", 2097.0, 0, 1, 2 }, { "tempos-depois", 2104.0, 0, 0, 3 }, { "tempos-barra", 2097.0, 1, 0, 3 } };
    player_shot_video(0);   // no real source here: the scene cards only wait for one with a video
    assert(ajustes_shot_valor("iaTvLocal", 2));
    for (int ar = 0; ar < 2; ar++) {
      { int alvo = ar ? IDIOMA_AR : IDIOMA_EN, v = 0;
        do ajustes_shot_valor("idioma", ++v); while (v < 40 && ajustes_idioma() != alvo);
        assert(ajustes_idioma() == alvo); }
      for (int i = 0; i < 6; i++) {
        char nome[48]; snprintf(nome, sizeof nome, "%s%s", Q[i].nome, ar ? "-ar" : "");
        simPos = Q[i].pos; estado(Q[i].ctl); player_shot_ia_cenas(t, Q[i].n, Q[i].aberta);
        if (i == 4) { player_shot_estado(relogio, 2099.0f, 3360.0f, 1, 0, 0, 0); player_shot_esconder(); quadros(3);   // seen first, then over
                      player_shot_estado(relogio, 2104.0f, 3360.0f, 1, 0, 0, 0); player_shot_esconder(); }
        quadros(30); salvar(nome);
        assert(player_shot_cartao_ia() == (i != 0));
      }
    }
    // Mark it while the end isn't known: it waits
    simPos = 2097.0; estado(0); player_shot_ia_cenas(t, 2, 1); quadros(3);
    toque(SDLK_RETURN); assert(player_shot_ed_pendente() && !player_shot_cartao_ia());
  }
  puts("ok  AI card: 5 s before, during, open end, after");
  puts("marcar_shot: ok");
  fflush(stdout); _exit(0);
}
