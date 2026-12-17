// NUVIO CLEAN LEGACY: A ABERTURA DO NUVIO CLEAN, REGRAS SEM DESENHO (porte de
// CleanStreamOpeningIntro.kt do Nuvio Clean). Tempo, curvas e o contorno do simbolo (o
// triangulo de cantos arredondados). Testado em tests/cleanaberturaregras.sh.
#ifndef NV_CLEANABERTURAREGRAS_H
#define NV_CLEANABERTURAREGRAS_H

#define CAB_TOTAL_MS 3450.0f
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

#endif
