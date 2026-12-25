// Nuvio Clean Legacy: under the idle screen the app is not drawn (esmaecer_cobre_tudo, 25/12/2026).
// The same picture must come out with and without the hidden app, and waking shows the app at once.
//   bash tests/descanso_cobre.sh
#include "descanso.h"
#include "esmaecer.h"
#include "gfx.h"
#include "layout.h"
#include "text.h"
#include "tex_cache.h"
#include "catalogo.h"
#include "ajustes.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Window *win;
static unsigned char a[1920 * 1080 * 4], b[1920 * 1080 * 4];
static double fill;
static GLuint fbo;
// Seis titulos do catalogo embarcado: "fundo|poster|logo|titulo|genero|meta|cl|sinopse".
static void semearCatalogo(void) {
  static CatItem itens[6];
  char linha[2048];
  FILE *f = fopen("deploy/app/art/catalogo.txt", "r");
  int n = 0;
  assert(f);
  memset(itens, 0, sizeof itens);
  while (n < 6 && fgets(linha, sizeof linha, f)) {
    char *c[8], *p = linha;
    int k;
    for (k = 0; k < 8; k++) { c[k] = p; p = p ? strchr(p, '|') : NULL; if (p) *p++ = 0; }
    if (!c[7]) continue;
    c[7][strcspn(c[7], "\n")] = 0;
    snprintf(itens[n].imdb, sizeof itens[n].imdb, "tt-desc-%02d", n);
    snprintf(itens[n].tipo, sizeof itens[n].tipo, "movie");
    snprintf(itens[n].backdrop, sizeof itens[n].backdrop, "deploy/app/art/%s", c[0]);
    snprintf(itens[n].poster, sizeof itens[n].poster, "deploy/app/art/%s", c[1]);
    snprintf(itens[n].logo, sizeof itens[n].logo, "deploy/app/art/%s", c[2]);
    snprintf(itens[n].titulo, sizeof itens[n].titulo, "%s", c[3]);
    snprintf(itens[n].genero, sizeof itens[n].genero, "%s", c[4]);
    snprintf(itens[n].meta, sizeof itens[n].meta, "%s", c[5]);
    snprintf(itens[n].sinopse, sizeof itens[n].sinopse, "%s", c[7]);
    n++;
  }
  fclose(f);
  cat_definir_tudo(itens, n, NULL, 0);
}


// Something busy in the app's place: cards, a half-clear layer, text and a clip left on.
static void appFalso(void) {
  for (int i = 0; i < 12; i++)
    gfx_cor((GfxRect){ 40.0f + 150.0f * i, 200.0f, 140.0f, 500.0f }, 0.1f, 0.9f, 0.3f, 0.2f, 0.7f);
  gfx_cor((GfxRect){ 0, 0, 1000.0f, 900.0f }, 0.2f, 0.1f, 0.8f, 0.4f, 0.5f);
  txt_desenhar_alpha(txt_linha(TXT_TITULO1, "Home", 255, 255, 255, 255), 100, 100, 1.0f);
}
static void quadro(unsigned t, float dt, int comApp, unsigned char *dst) {
  SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
  esmaecer_quadro(t, dt, 0);
  descanso_quadro(t, dt, esmaecer_descanso(), esmaecer_estilo_atual(), DESC_FONTE_CATALOGO);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, 1920, 1080);
  gfx_novo_quadro(); gfx_sem_recorte();
  glClearColor(0.05f, 0.06f, 0.07f, 1); glClear(GL_COLOR_BUFFER_BIT);
  gfx_ambiente(1.0f);
  if (comApp) appFalso();
  esmaecer_desenhar(t);
  fill = gfx_fill_gpu;
  glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  if (dst) glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, dst);
}
static int maiorDif(void) {
  int m = 0;
  for (size_t i = 0; i < sizeof a; i++) { int d = abs((int)a[i] - (int)b[i]); if (d > m) m = d; }
  return m;
}
int main(void) {
  assert(SDL_Init(SDL_INIT_VIDEO) == 0);
  IMG_Init(IMG_INIT_JPG | IMG_INIT_PNG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  win = SDL_CreateWindow("t", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  assert(win && SDL_GL_CreateContext(win));
  { GLuint tx; glGenTextures(1, &tx); glBindTexture(GL_TEXTURE_2D, tx);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1920, 1080, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tx, 0);
    glViewport(0, 0, 1920, 1080); }
  assert(gfx_iniciar()); gfx_tamanho_alvo(1920, 1080);
  assert(txt_iniciar("deploy/app", 1)); tex_iniciar(64); ajustes_iniciar();
  semearCatalogo();
  for (int estilo = ESM_ESTILO_VITRINE; estilo <= ESM_ESTILO_RELOGIO; estilo++) {
    unsigned t = 100000u; int coberto = 0;
    esmaecer_reiniciar(); esmaecer_escolha(1); esmaecer_estilo(estilo);
    for (int i = 0; i < 450; i++) {
      t += 100;
      quadro(t, 0.1f, i % 10 == 0, NULL); SDL_Delay(2);
    }
    assert(esmaecer_descanso());
    quadro(t, 0, 1, a); double com = fill;
    quadro(t, 0, 0, b); double sem = fill;
    for (size_t i = 0; i < sizeof b; i += 4) coberto += b[i] + b[i + 1] + b[i + 2] > 60;
    printf("style %d: biggest difference %d, lit pixels %d, painted %.2f -> %.2f screens\n", estilo, maiorDif(), coberto, com, sem);
    assert(maiorDif() == 0 && coberto > 2000 && sem < com);
    // waking: this very frame draws the app
    assert(esmaecer_entrada(t + 16, 1) == 1 && !esmaecer_cobre_tudo(t + 16));
    quadro(t + 16, 0.016f, 1, a);
    { const unsigned char *p = a + ((size_t)(1079 - 600) * 1920 + 1100) * 4; assert(p[0] > 120); }
  }
  puts("ok: the idle screen looks the same without the hidden app, and waking shows the app");
  return 0;
}
