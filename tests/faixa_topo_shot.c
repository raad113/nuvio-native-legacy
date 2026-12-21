// Nuvio Clean Legacy: the band at the top of a poster (award, release date) must cover the poster's
// top edge, with no strip of the poster above it (the owner's photo, 21/12/2026: Vice, "Oscar
// Nominee"). Draws a yellow card the way the Home does (GFX_CARD, focused) and the band on top,
// then reads the pixels down the middle column.
//   bash tests/faixa_topo_shot.sh
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "ajustes.h"
#include "badges.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int LW = 1920, LH = 1080;
static unsigned char rgba[1920 * 1080 * 4];
static GLuint fbo, fboTex;

static const unsigned char *px(int x, int y) {   // top-left origin
  return rgba + ((size_t)(LH - 1 - y) * LW + x) * 4;
}

int main(void) {
  assert(SDL_Init(SDL_INIT_VIDEO) == 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_Window *w = SDL_CreateWindow("faixa", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN); assert(w);
  SDL_GLContext gl = SDL_GL_CreateContext(w); assert(gl);
  glGenTextures(1, &fboTex); glBindTexture(GL_TEXTURE_2D, fboTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, LW, LH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTex, 0);
  glViewport(0, 0, LW, LH); gfx_tamanho_alvo(LW, LH); assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1)); tex_iniciar(64);
  ajustes_dir(getenv("NUVIO_DADOS")); ajustes_iniciar();

  // A plain yellow texture for the poster
  static unsigned char am[64 * 96 * 4];
  for (int i = 0; i < 64 * 96; i++) { am[i * 4] = 240; am[i * 4 + 1] = 230; am[i * 4 + 2] = 40; am[i * 4 + 3] = 255; }
  GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 96, 0, GL_RGBA, GL_UNSIGNED_BYTE, am);

  int falhou = 0;
  float focos[2] = { 0.0f, 1.0f };
  for (int k = 0; k < 2; k++) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    GfxRect card = { 800.0f, 300.0f, 300.0f, 450.0f };
    float raio = 0.06f;
    gfx_rect(card, t, GFX_CARD, focos[k], 0.0f, 0.0f, raio, 0, 0, 0, 1.0f);
    float hp = badges_faixa_topo(card, raio, 0.0f, "Oscar Nominee", 0.09f, 0.42f, 0.40f, 0, 0, 1.0f);
    glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, LW, LH, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    // Down the middle and near each side: from the card's top, yellow must never show above the band
    int xs[3] = { 950, 830, 1070 };
    for (int q = 0; q < 3; q++) {
      int primeiroAmarelo = -1, primeiraFaixa = -1;
      for (int y = 290; y < 300 + (int)hp; y++) {
        const unsigned char *p = px(xs[q], y);
        int amarelo = p[0] > 150 && p[1] > 140 && p[2] < 120;
        int faixa = p[0] < 80 && p[1] > 70 && p[1] < 150 && p[2] > 60 && p[2] < 140;
        if (amarelo && primeiroAmarelo < 0) primeiroAmarelo = y;
        if (faixa && primeiraFaixa < 0) primeiraFaixa = y;
      }
      printf("foco %.0f x=%d: band from y=%d, poster yellow first at y=%d (band height %.0f)\n",
             focos[k], xs[q], primeiraFaixa, primeiroAmarelo, hp);
      if (primeiroAmarelo >= 0 && primeiroAmarelo < 300 + (int)hp - 2) falhou = 1;
    }
  }
  printf(falhou ? "FAILED: poster shows above the band\n" : "ok: the band covers the poster's top\n");
  (void)w; (void)gl;
  return falhou;
}
