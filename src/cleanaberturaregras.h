// NUVIO CLEAN LEGACY: A ABERTURA DO NUVIO CLEAN, REGRAS SEM DESENHO (porte de
// CleanStreamOpeningIntro.kt do Nuvio Clean). Tempo, curvas e o contorno do simbolo (o
// triangulo de cantos arredondados). Testado em tests/cleanaberturaregras.sh.
#ifndef NV_CLEANABERTURAREGRAS_H
#define NV_CLEANABERTURAREGRAS_H

#define CAB_LOGO_MS  3450.0f   // o logo ja saiu
#define CAB_TOTAL_MS 6000.0f   // e o credito tambem
// Cores (0xRRGGBB) da abertura do Nuvio Clean
#define CAB_NOITE   0x0A111B
#define CAB_MARINHO 0x121A28
#define CAB_TEAL    0x248795
#define CAB_MENTA   0x7BF1CC
#define CAB_VERDE   0x3FE08A
#define CAB_MARCA_TEAL 0x2BB5B8
#define CAB_AZUL    0x2A8FD0
#define CAB_MIOLO   0x0F2230

// As curvas do Kotlin: SoftOut (0.22,1,0.36,1, a padrao de `phase`), SoftInOut
// (0.65,0,0.35,1), ZoomIn (0.55,0,0.9,0.4) e linear.
enum { CAB_SAIDA, CAB_SUAVE, CAB_ZOOM, CAB_LINEAR, CAB_N_CURVAS };
float cab_curva(int curva, float x);
// 0..1 para t entre de e ate, com a curva.
float cab_fase(float t_ms, float de, float ate, int curva);
// O "pop": passa um pouco de 1 e volta (12 %).
float cab_pop(float p);

typedef struct { float x, y; } CabPonto;
#define CAB_CONTORNO_MAX 96
// O contorno do simbolo num quadrado de lado s: pontos (0.14,0.08) (0.92,0.50) (0.14,0.92),
// cantos de raio `raio`, na ordem do Kotlin, fechado (o ultimo ponto = o primeiro).
int cab_contorno(float s, float raio, CabPonto *out, int max);
float cab_comprimento(const CabPonto *v, int n);
// O ponto a essa fracao (0..1) do comprimento.
CabPonto cab_ponto_em(const CabPonto *v, int n, float fracao);

// --- O que fazer com um evento enquanto a abertura toca (ou logo depois) ---
// Qualquer botao ou toque pula e e engolido: o soltar e as repeticoes da tecla tambem, e o toque
// inteiro (o SDL manda o clique de mouse inventado antes do dedo) ate o dedo levantar.
enum { CAB_EV_TECLA_DESCE, CAB_EV_TECLA_SOBE, CAB_EV_TOQUE_DESCE, CAB_EV_TOQUE_SOBE,
       CAB_EV_MOUSE_DESCE, CAB_EV_MOUSE_SOBE, CAB_EV_PONTEIRO, CAB_EV_OUTRO };
enum { CAB_PASSA, CAB_ENGOLE, CAB_PULA };
typedef struct { int tecla; int toque; } CabEngolir;   // tecla 0 = nenhuma
// `doToque` = o evento de mouse foi inventado a partir de um toque (SDL_TOUCH_MOUSEID).
int cab_evento(CabEngolir *e, int ativa, int tipo, int doToque, int scancode, int repete);

// O CREDITO (o dono, 27/12/2026: "stays longer after the intro", "move from the bottom of the screen and being
// bigger"): sobe de baixo da tela, pequeno; quando o logo sai, vai para o meio crescendo; o coracao bate duas
// vezes; e some com o palco. `y`: o centro, em fracao da altura da tela; `escala` 1 = o tamanho final.
typedef struct { float y, escala, alfa, coracao, luz; } CabCredito;
CabCredito cab_credito_em(float t_ms);

// "Feito com ♥ por Raad" ja traduzido: o texto antes e depois do coracao, na ordem da tela
// (arabe le da direita para a esquerda: a primeira parte fica a direita). 0 = sem coracao
// (tudo em `esq`). O coracao e desenhado a parte: so a Inter tem esse glifo.
int cab_credito(const char *s, char *esq, unsigned ne, char *dir, unsigned nd);

#endif
