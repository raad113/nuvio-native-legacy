// Ver cleanabertura.h. As medidas sao as do Kotlin: o simbolo tem 26 % da altura da tela.
#include "cleanabertura.h"
#include "cleanaberturaregras.h"
#include "ajustes.h"
#include "logoapp.h"
#include "gfx.h"
#include "layout.h"
#include "text.h"
#include "idioma.h"
#include <SDL2/SDL_image.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef NV_ANDROID
#include "android.h"
#endif

enum { T_CHEIA, T_MIOLO, T_SETA, T_BRILHO, T_NUVIO, T_CLEAN, T_LSIMB, T_LNUVIO, T_LCLEAN, T_N };
static const char *const ARQ[T_N] = { "nuvioclean-marca-cheia.png", "nuvioclean-miolo.png", "nuvioclean-seta.png",
                                      "nuvioclean-brilho.png", "nuvioclean-palavra-nuvio.png", "nuvioclean-palavra-clean.png",
                                      "logo-novo-simbolo.png", "legado-palavra-nuvio.png", "legado-palavra-clean.png" };
// O estilo segue o logo escolhido (dono, 17/12/2026): com o do Nuvio Clean, o play verde-azulado;
// com o original do legacy, o play original (ciano -> azul -> roxo), luz roxo-azulada e
// "NUVIO" / "CLEAN LEGACY".
static int legado;
#define LEG_FUNDO   0x0D101E
#define LEG_CIANO   0x14E7FF
#define LEG_AZUL    0x1AB6FF
#define LEG_ROXO    0xB443FF
#define LEG_BRILHO  0x5A4BFF
static GLuint tex[T_N];
static float asp[T_N];
static char dir[512] = ".";
static int ativa;
static Uint32 inicio;

static GLuint carregar(const char *nome, float *aspecto) {
  char cam[700]; snprintf(cam, sizeof cam, "%s/marcas/%s", dir, nome);
  SDL_Surface *s = IMG_Load(cam), *c;
  GLuint t = 0;
  if (!s) { printf("[abertura-nc] sem %s\n", nome); return 0; }
  c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);
  SDL_FreeSurface(s);
  if (!c) return 0;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, c->w, c->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, c->pixels);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  gfx_tex_esquecer(0);
  *aspecto = c->h > 0 ? (float)c->w / (float)c->h : 1.0f;
  SDL_FreeSurface(c);
  return t;
}

void cleanabertura_iniciar(const char *dirArte) { snprintf(dir, sizeof dir, "%s", dirArte && dirArte[0] ? dirArte : "."); }

int cleanabertura_pode_voltar(void) {
#ifdef NV_ANDROID
  return android_abertura_permitida();
#else
  return 1;
#endif
}

void cleanabertura_comecar(void) {
  for (int i = 0; i < T_N; i++) if (!tex[i]) tex[i] = carregar(ARQ[i], &asp[i]);
  legado = logoapp_atual() != LOGO_NUVIOCLEAN;
  if (!tex[T_CHEIA] || (legado && (!tex[T_LSIMB] || !tex[T_LNUVIO] || !tex[T_LCLEAN]))) return;   // sem a arte, sem abertura
  ativa = 1; inicio = 0;   // o relogio (e o som) comecam no primeiro quadro desenhado
}

int  cleanabertura_ativa(void) { return ativa; }
void cleanabertura_pular(void) { ativa = 0; }

static float cr(int c) { return ((c >> 16) & 255) / 255.0f; }
static float cg(int c) { return ((c >> 8) & 255) / 255.0f; }
static float cb(int c) { return (c & 255) / 255.0f; }

// Uma imagem colorida (RGB da arte) centrada em (x, y), com largura w
static void imagem(int i, float x, float y, float w, float h, float a) {
  if (!tex[i] || a <= 0.004f) return;
  gfx_tex_aspect_atual = 0.0f;
  gfx_rect((GfxRect){ x - w * 0.5f, y - h * 0.5f, w, h }, tex[i], GFX_TEXTO, 0, 0, 0, 0.0f, 1, 1, 1, a);
}
// O brilho branco (radial) tingido, raio r em torno de (x, y)
static void brilho(float x, float y, float rx, float ry, int cor, float a) {
  if (!tex[T_BRILHO] || a <= 0.004f) return;
  gfx_tex_aspect_atual = 0.0f;
  gfx_rect((GfxRect){ x - rx, y - ry, rx * 2, ry * 2 }, tex[T_BRILHO], GFX_MARCA, 0, 0, 0, 0.0f, cr(cor), cg(cor), cb(cor), a);
}
// A cor do degrade do simbolo (verde -> teal -> azul, na diagonal) num ponto do quadrado
static void corDegrade(float f, float *r, float *g, float *b) {
  int c0 = legado ? LEG_CIANO : CAB_VERDE, c1 = legado ? LEG_AZUL : CAB_MARCA_TEAL, c2 = legado ? LEG_ROXO : CAB_AZUL;
  int a = f < 0.5f ? c0 : c1, z = f < 0.5f ? c1 : c2;
  float t = f < 0.5f ? f * 2.0f : f * 2.0f - 1.0f;
  *r = cr(a) + (cr(z) - cr(a)) * t; *g = cg(a) + (cg(z) - cg(a)) * t; *b = cb(a) + (cb(z) - cb(a)) * t;
}

int cleanabertura_desenhar(Uint32 agora) {
  if (!ativa) return 0;
  if (!inicio) {
    inicio = agora ? agora : 1;
#ifdef NV_ANDROID
    if (ajustes_som_abertura() < 2) android_som_abertura(ajustes_som_abertura());
#endif
  }
  float t = (float)(agora - inicio);
  if (t >= CAB_TOTAL_MS) { ativa = 0; return 0; }
  const float W = NV_TELA_W, H = NV_TELA_H, m = H * 0.26f;
  const float A = 1.0f - cab_fase(t, 2750, CAB_LOGO_MS, CAB_SUAVE);   // o logo some
  const float P = 1.0f - cab_fase(t, 5350, CAB_TOTAL_MS, CAB_SUAVE);  // o palco fica ate o credito acabar
  const float bg = cab_fase(t, 0, 450, CAB_SAIDA), fill = cab_fase(t, 1000, 1300, CAB_SAIDA);
  const float gx = W * 0.5f, gy = H * 0.5f - m * 0.45f;              // centro do brilho atras do logo

  // O palco: azul-noite com o brilho teal subindo de baixo
  { int fundo = legado ? LEG_FUNDO : CAB_NOITE;
    gfx_cor((GfxRect){ 0, 0, W, H }, 0.0f, cr(fundo), cg(fundo), cb(fundo), P); }
  brilho(W * 0.5f, H * 1.15f, H * 1.1f * (W / H) * 0.75f, H * 1.1f, legado ? LEG_BRILHO : CAB_TEAL, (legado ? 0.40f : 0.55f) * bg * P);
  brilho(gx, gy, m * 1.6f, m * 1.6f, legado ? LEG_BRILHO : CAB_MARCA_TEAL, (0.10f * bg + 0.18f * fill) * A);
  { float flash = t < 1050 ? 0.0f : (1.0f - cab_fase(t, 1050, 1600, CAB_SAIDA)) * (legado ? 0.22f : 0.35f);
    brilho(gx, gy, m * 1.2f, m * 1.2f, 0xFFFFFF, flash * A); }

  // O logo e o nome, que se aproximam no fim
  float zoom = 1.0f + 0.7f * cab_fase(t, 2750, 3450, CAB_ZOOM);
  gfx_transformar(W * 0.5f, H * 0.5f, zoom, 0, 0);
  float mx = W * 0.5f - m * 0.5f, my = H * 0.5f - m * 0.95f;       // canto do quadrado do simbolo
  // 1. O contorno se desenha em luz, com a ponta brilhante
  float trace = cab_fase(t, 200, 1050, CAB_SUAVE);
  if (trace > 0.0f && fill < 1.0f) {
    static CabPonto v[CAB_CONTORNO_MAX]; static int n; static float feito;
    if (feito != m) { n = cab_contorno(m, 0.16f * m, v, CAB_CONTORNO_MAX); feito = m; }
    float linha = (1.0f - fill) * A, passo = m * 0.012f, total = cab_comprimento(v, n) * trace;
    static const float LARG[3] = { 0.10f, 0.06f, 0.025f }, ALFA[3] = { 0.10f, 0.20f, 1.0f };
    for (float d = 0.0f; d <= total; d += passo) {
      CabPonto p = cab_ponto_em(v, n, d / cab_comprimento(v, n));
      float r, g, b; corDegrade((p.x + p.y) / (2.0f * m), &r, &g, &b);
      for (int k = 0; k < 3; k++) {
        float l = LARG[k] * m;
        gfx_cor((GfxRect){ mx + p.x - l * 0.5f, my + p.y - l * 0.5f, l, l }, 0.5f, r, g, b, ALFA[k] * linha);
      }
    }
    if (trace < 1.0f) { CabPonto h = cab_ponto_em(v, n, trace); brilho(mx + h.x, my + h.y, 0.09f * m, 0.09f * m, 0xFFFFFF, 0.9f * linha); }
  }
  // 2. Enche: o degrade, o miolo escuro e a seta branca aparecem com um "pop"
  if (fill > 0.0f) {
    float cx = mx + 0.40f * m, cy = my + 0.50f * m, k = 0.92f + 0.08f * cab_pop(fill);
    float px = cx + (mx + m * 0.5f - cx) * k, py = cy + (my + m * 0.5f - cy) * k;
    if (legado) {
      // O play original inteiro (degrade, miolo e seta ja na arte), no lugar do triangulo
      float h = m * 0.88f * k, w = h * asp[T_LSIMB];
      float lx = cx + (mx + 0.53f * m - cx) * k, ly = cy + (my + 0.50f * m - cy) * k;
      imagem(T_LSIMB, lx, ly, w, h, fill * A);
    } else {
    imagem(T_CHEIA, px, py, m * k, m * k, fill * A);
    imagem(T_MIOLO, px, py, m * k, m * k, fill * A);
    float seta = cab_pop(cab_fase(t, 1100, 1450, CAB_SAIDA));
    if (seta > 0.0f) {
      // a seta ja esta desenhada na escala certa em torno de (0.42, 0.50): cresce de la
      float sx = mx + 0.42f * m, sy = my + 0.50f * m, s2 = k * seta;
      float qx = cx + (sx - cx) * k + (mx + m * 0.5f - sx) * s2, qy = cy + (sy - cy) * k + (my + m * 0.5f - sy) * s2;
      imagem(T_SETA, qx, qy, m * s2, m * s2, cab_fase(t, 1100, 1250, CAB_SAIDA) * A);
    }
    }
  }
  // 3. "nuvio" e "clean" sobem
  { int tn = legado ? T_LNUVIO : T_NUVIO, tc = legado ? T_LCLEAN : T_CLEAN;
    float p = cab_fase(t, 1250, 1750, CAB_SAIDA), h = m * (legado ? 0.22f : 0.30f), w = h * asp[tn];
    float y = my + m * 1.12f + h * 0.5f + (1.0f - p) * 28.0f;
    imagem(tn, W * 0.5f, y, w, h, p * A);
    float q = cab_fase(t, 1400, 1900, CAB_SAIDA), h2 = m * (legado ? 0.11f : 0.20f), w2 = h2 * asp[tc] * (1.12f - 0.12f * q);
    imagem(tc, W * 0.5f, y + h * 0.5f + m * (legado ? 0.09f : 0.06f) + h2 * 0.5f + (1.0f - q) * 22.0f - (1.0f - p) * 28.0f, w2, h2, q * A); }
  gfx_sem_transformar();

  // O reflexo que passa pelo logo e pelo nome
  { float f = (t - 1800.0f) / 700.0f;
    if (f > 0.0f && f < 1.0f) {
      float forca = sinf(f * 3.14159265f), x = W * (0.30f + 0.40f * cab_curva(CAB_SUAVE, f));
      brilho(x, gy, W * 0.35f, 3.0f, 0xFFFFFF, 0.35f * forca * A);
      brilho(x, gy, 60.0f, 60.0f, 0xFFFFFF, 0.55f * forca * A);
      brilho(x, gy, 60.0f, 60.0f, legado ? LEG_CIANO : CAB_MENTA, 0.15f * forca * A);
    } }

  // "Feito com ♥ por Raad": de baixo para o meio, crescendo (cab_credito_em)
  { CabCredito k = cab_credito_em(t);
    if (k.alfa > 0.004f) {
      // Uma ou duas linhas (a traducao traz o "|"; o arabe, a pedido do dono, 27/12/2026)
      const float FINAL = 1.42f;   // a letra de 52 no tamanho final
      char texto[320], *lin[2] = { texto, NULL };
      float cy = H * k.y, largo = 0.0f, meia = 0.0f;
      snprintf(texto, sizeof texto, "%s", i18n("Feito com \xe2\x99\xa5 por Raad"));
      { char *q = strchr(texto, '|'); if (q) { *q++ = 0; lin[1] = q + strspn(q, " "); meia = 38.0f; } }
      k.escala *= FINAL;
      for (int volta = 0; volta < 2; volta++) {   // 0 = mede e poe a luz; 1 = desenha
        for (int j = 0; j < 2 && lin[j]; j++) {
          // O coracao vai a parte, na Inter (so ela tem o glifo; as outras fontes o tirariam)
          char esq[160], dir[160];
          int tem = cab_credito(lin[j], esq, sizeof esq, dir, sizeof dir), n = 0, cor = -1;
          TxtLinha l[3];
          float gap = 22.0f, total = 0.0f, x, ly = cy + (j ? meia : -meia) * k.escala;
          if (esq[0]) l[n++] = txt_linha_familia(TXT_G52B, esq, 255, 255, 255, 255, TXT_FAMILIA_INTER);
          if (tem) { cor = n; l[n++] = txt_linha_familia(TXT_G52B, "\xe2\x99\xa5", 255, 84, 112, 255, TXT_FAMILIA_INTER); }
          if (tem && dir[0]) l[n++] = txt_linha_familia(TXT_G52B, dir, 255, 255, 255, 255, TXT_FAMILIA_INTER);
          for (int i = 0; i < n; i++) total += (float)l[i].w + (i ? gap : 0.0f);
          if (!volta) { if (total > largo) largo = total; continue; }
          x = -total * 0.5f;
          for (int i = 0; i < n; i++) {
            // Cada parte cresce em torno do proprio centro, que se afasta do meio na mesma escala
            float px = W * 0.5f + (x + (float)l[i].w * 0.5f) * k.escala;
            if (i == cor) brilho(px, ly, 125.0f * k.coracao, 125.0f * k.coracao, 0xFF5470, 0.9f * (k.coracao - 1.0f) * k.luz);
            gfx_transformar(px, ly, k.escala * (i == cor ? k.coracao : 1.0f), 0, 0);
            txt_desenhar_alpha(l[i], px - (float)l[i].w * 0.5f, ly - (float)l[i].h * 0.5f, k.alfa);
            gfx_sem_transformar();
            x += (float)l[i].w + gap;
          }
        }
        if (!volta) brilho(W * 0.5f, cy, largo * 0.75f * FINAL, H * 0.24f + meia, legado ? LEG_BRILHO : CAB_MARCA_TEAL, 0.30f * k.luz);
      }
      // O reflexo que passa pelo nome
      { float f = (t - 4150.0f) / 900.0f;
        if (f > 0.0f && f < 1.0f)
          brilho(W * (0.28f + 0.44f * cab_curva(CAB_SUAVE, f)), cy + 64.0f + meia * k.escala, W * 0.16f, 3.0f, 0xFFFFFF, 0.55f * sinf(f * 3.14159265f)); }
    } }
  return 1;
}
