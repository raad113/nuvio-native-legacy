// Ver cleanpin.h.
#include "cleanpin.h"
#include "layout.h"
#include "idioma.h"
#include "text.h"
#include "ponteiro.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// --- As caixas e a roda ---------------------------------------------------------------------
void cleanpin_caixas_desenhar(int n, float cx, float y, float tremor, float alfa) {
  const float w = 56.0f, gap = 28.0f, total = CP_PIN_LEN * w + (CP_PIN_LEN - 1) * gap;
  float x0 = cx - total * 0.5f + tremor;
  for (int i = 0; i < CP_PIN_LEN; i++) {
    float x = x0 + i * (w + gap);
    gfx_cor((GfxRect){ x, y + 46.0f, w, 3.0f }, 0.5f, 1, 1, 1, 0.85f * alfa);
    if (i < n) gfx_rect((GfxRect){ x + w * 0.5f - 11.0f, y + 12.0f, 22.0f, 22.0f }, 0, GFX_DISCO, 0, 0, 0, 0, 1, 1, 1, 0.96f * alfa);
  }
}

static void numero(const char *s, float x, float y, int grande, float alfa) {
  TxtLinha som = txt_linha(grande ? TXT_TITULO1 : TXT_TITULO2, s, 0, 0, 0, 255);
  TxtLinha l = txt_linha(grande ? TXT_TITULO1 : TXT_TITULO2, s, 255, 255, 255, 255);
  txt_desenhar_alpha(som, x - som.w * 0.5f + 2.0f, y - som.h * 0.5f + 3.0f, 0.45f * alfa);
  txt_desenhar_alpha(l, x - l.w * 0.5f, y - l.h * 0.5f, alfa);
}

// Uma seta (o triangulo de "reproduzir" girado) para cima ou para baixo
static void seta(float x, float y, int paraCima, float alfa) {
  gfx_girar(paraCima ? -1.5707963f : 1.5707963f, x, y);
  gfx_rect((GfxRect){ x - 12.0f, y - 12.0f, 24.0f, 24.0f }, 0, GFX_PLAY, 0, 0, 0, 0, 1, 1, 1, alfa);
  gfx_sem_girar();
}

void cleanpin_dial_desenhar(const CpDial *d, float cx, float cy, float alfa,
                            void (*alvo)(int tecla, int b), int b) {
  static const char LINHAS[3][3][2] = { { "1", "2", "3" }, { "4", "5", "6" }, { "7", "8", "9" } };
  const float R = 165.0f, rc = 56.0f, dx = 104.0f;
  if (alfa <= 0.004f) return;
  // O disco de vidro: claro, com a borda brilhante; os posteres aparecem atraves
  gfx_cor((GfxRect){ cx - R, cy - R, R * 2, R * 2 }, 0.5f, 1, 1, 1, 0.08f * alfa);
  gfx_anel_fora((GfxRect){ cx - R, cy - R, R * 2, R * 2 }, 0.5f, 0.0f, 2.5f, 1, 1, 1, 0.55f * alfa);
  // O botao do meio
  gfx_cor((GfxRect){ cx - rc, cy - rc, rc * 2, rc * 2 }, 0.5f, 1, 1, 1, 0.14f * alfa);
  gfx_anel_fora((GfxRect){ cx - rc, cy - rc, rc * 2, rc * 2 }, 0.5f, 0.0f, 2.0f, 1, 1, 1, 0.45f * alfa);
  const int l = d->linha;
  numero(LINHAS[l][0], cx - dx, cy, 0, alfa);
  numero(LINHAS[l][1], cx, cy, 1, alfa);
  numero(LINHAS[l][2], cx + dx, cy, 0, alfa);
  // Em cima e embaixo: as setas (ou o 0 embaixo do 7 8 9)
  if (l > 0) seta(cx, cy - 122.0f, 1, 0.55f * alfa);
  if (l < 2) seta(cx, cy + 122.0f, 0, 0.55f * alfa);
  else numero("0", cx, cy + 118.0f, 0, alfa);
  // Os pontos das linhas ao lado
  for (int i = 0; i < 3; i++)
    gfx_rect((GfxRect){ cx + R + 26.0f, cy - 30.0f + i * 24.0f, 12.0f, 12.0f }, 0, GFX_DISCO, 0, 0, 0, 0, 1, 1, 1, (i == l ? 0.95f : 0.30f) * alfa);
  // Toque: os numeros e as setas
  if (alvo) {
    ponteiro_alvo(cx - dx - 48, cy - 48, 96, 96, NULL, alvo, CP_ESQ, b);
    ponteiro_alvo(cx - rc, cy - rc, rc * 2, rc * 2, NULL, alvo, CP_OK, b);
    ponteiro_alvo(cx + dx - 48, cy - 48, 96, 96, NULL, alvo, CP_DIR, b);
    if (l > 0) ponteiro_alvo(cx - 48, cy - 122.0f - 36, 96, 72, NULL, alvo, CP_CIMA, b);
    ponteiro_alvo(cx - 48, cy + 122.0f - 36, 96, 72, NULL, alvo, CP_BAIXO, b);
  }
}

// One key of the guide: a round key cap with an arrow (0 = right, radians) or a word.
static void guiaTecla(float x, float yc, const char *palavra, float giro, float alfa) {
  TxtLinha l;
  float w = 56.0f;
  if (palavra) { l = txt_linha(TXT_G20B, palavra, 255, 255, 255, 255); if ((float)l.w + 32.0f > w) w = (float)l.w + 32.0f; }
  { GfxRect c = { x, yc - 28.0f, w, 56.0f };
    gfx_cor(c, 0.5f, 1, 1, 1, 0.14f * alfa);
    gfx_anel_fora(c, 0.5f, 0.0f, 2.0f, 1, 1, 1, 0.45f * alfa); }
  if (palavra) { txt_desenhar_alpha(l, x + (w - (float)l.w) * 0.5f, yc - (float)l.h * 0.5f, alfa); return; }
  gfx_girar(giro, x + 28.0f, yc);
  gfx_rect((GfxRect){ x + 17.0f, yc - 11.0f, 22.0f, 22.0f }, 0, GFX_PLAY, 0, 0, 0, 0, 1, 1, 1, 0.95f * alfa);
  gfx_sem_girar();
}

void cleanpin_guia_desenhar(const CpDial *d, float x, float cy, float alfa) {
  const float passo = 70.0f, tx = x + 128.0f, larg = 560.0f;
  float y = cy - passo * 2.5f + 12.0f;
  int i, l = d->linha;
  if (alfa <= 0.004f) return;
  { TxtLinha t = txt_linha(TXT_G26B, "Como usar a roda", 255, 255, 255, 255);
    txt_desenhar_alpha(t, x, y - 76.0f, alfa); }
  for (i = 0; i < 6; i++, y += passo) {
    char s[96];
    TxtLinha t;
    switch (i) {
      case 0: guiaTecla(x, y, NULL, 3.1415927f, alfa); snprintf(s, sizeof s, i18n("entra o %d (número da esquerda)"), l * 3 + 1); break;
      case 1: guiaTecla(x, y, "OK", 0, alfa); snprintf(s, sizeof s, i18n("entra o %d (número do meio)"), l * 3 + 2); break;
      case 2: guiaTecla(x, y, NULL, 0, alfa); snprintf(s, sizeof s, i18n("entra o %d (número da direita)"), l * 3 + 3); break;
      case 3: guiaTecla(x, y, NULL, -1.5707963f, alfa); snprintf(s, sizeof s, "%s", l > 0 ? i18n("números anteriores") : i18n("aqui não há mais números")); break;
      case 4: guiaTecla(x, y, NULL, 1.5707963f, alfa);
        snprintf(s, sizeof s, "%s", l == 0 ? i18n("mostra 4 5 6") : l == 1 ? i18n("mostra 7 8 9") : i18n("entra o 0")); break;
      default: guiaTecla(x, y, "Voltar", 0, alfa); snprintf(s, sizeof s, "%s", i18n("apaga um número")); break;
    }
    t = txt_linha_corta(TXT_G23B, s, 236, 238, 244, 255, larg);
    txt_desenhar_alpha(t, tx, y - (float)t.h * 0.5f, (i == 3 && l == 0 ? 0.5f : 1.0f) * alfa);
  }
}
