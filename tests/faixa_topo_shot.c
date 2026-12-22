// Nuvio Clean Legacy: the band at the top of a poster (award, release date) must cover the poster's
// top edge, with no strip of the poster above it (the owner's photo, 21/12/2026: Vice, "Oscar
// Nominee"), nor around the band at the poster's bottom. Draws a yellow card the way the Home does
// (GFX_CARD) with both bands on it, in every size, and reads every pixel under the bands.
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

  // Every poster size a row can have (Compact 0.85, Default 1, Large 1.2 of 212x318 and 260x390), at
  // whole and half-pixel places, with the corner radii of the settings and the text scales: inside the
  // band no pixel may show the poster (the owner, 22/12/2026: fine in Default, a strip in Compact).
  int falhou = 0, casos = 0;
  const float bases[2][2] = { { 212, 318 }, { 260, 390 } }, tams[3] = { 0.85f, 1.0f, 1.2f };
  const float raios[4] = { 0, 12, 24, 40 }, fracs[3] = { 0.0f, 0.35f, 0.5f }, escTxts[3] = { 0.85f, 1.0f, 1.3f };
  for (int e = 0; e < 3; e++) for (int b = 0; b < 2; b++) for (int s = 0; s < 3; s++)
  for (int q = 0; q < 4; q++) for (int fr = 0; fr < 3; fr++) for (int k = 0; k < 2; k++) {
    GfxRect card = { 700.0f + fracs[fr], 300.0f + fracs[fr], bases[b][0] * tams[s], bases[b][1] * tams[s] };
    float raio = raios[q] / card.h, ant, es = escTxts[e];
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    gfx_escala_txt_definir(es); ant = gfx_escala_txt_entrar();
    gfx_rect(card, t, GFX_CARD, (float)k, 0.0f, 0.0f, raio, 0, 0, 0, 1.0f);
    float hp = badges_faixa_topo(card, raio, 0.0f, "Oscar", 0.09f, 0.42f, 0.40f, 0, 0, 1.0f);
    float hb = 0.0f;
    badges_lancamento_em(card, raio, 1, "Oscar", 0.09f, 0.42f, 0.40f, 1.0f);
    hb = hp;
    gfx_escala_sair(ant);
    glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, LW, LH, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    int x0 = (int)(card.x * es) - 3, x1 = (int)((card.x + card.w) * es) + 3;
    int y0 = (int)(card.y * es) - 3, yb = (int)((card.y + hp) * es) - 1;
    int y2 = (int)((card.y + card.h - hb) * es) + 2, y3 = (int)((card.y + card.h) * es) + 3;
    int sujo = 0, fora = 0, sy = 0, sx = 0;
    for (int y = y0; y < y3; y++) {
      if (y == yb) y = y2;
      for (int x = x0; x < x1; x++) {
        const unsigned char *p = px(x, y);
        // the poster is yellow: red well above blue. The band and the white text never are.
        if (p[0] > p[2] + 40) { sujo++; if (!sy) { sy = y; sx = x; } }
      }
    }
    // The band must not stick out of the poster's rounded corner either
    if (raios[q] >= 24) {
      const unsigned char *p = px((int)((card.x + 2) * es), (int)((card.y + 2) * es));
      const unsigned char *g = px((int)((card.x + card.w - 2) * es), (int)((card.y + card.h - 2) * es));
      if (p[1] > 40 || g[1] > 40) fora = 1;
    }
    casos++;
    if (sujo || fora) {
      if (falhou < 12) printf("card %.0fx%.0f radius %.0f offset %.2f text %.2f focus %d: %d poster pixel(s) in the band (first x=%d y=%d, card top %.1f)%s\n",
             card.w, card.h, raios[q], fracs[fr], es, k, sujo, sx, sy, card.y * es, fora ? ", band outside the corner" : "");
      falhou++;
    }
  }
  printf("%d of %d cases failed\n", falhou, casos);
  printf(falhou ? "FAILED: poster shows above the band\n" : "ok: the band covers the poster's top\n");
  (void)w; (void)gl;
  return falhou != 0;
}
