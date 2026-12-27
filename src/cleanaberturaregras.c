// Ver cleanaberturaregras.h.
#include "cleanaberturaregras.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static float bez(float a, float b, float t) { float u = 1.0f - t; return 3 * u * u * t * a + 3 * u * t * t * b + t * t * t; }

float cab_curva(int curva, float x) {
  static const float P[3][4] = { { 0.22f, 1.0f, 0.36f, 1.0f }, { 0.65f, 0.0f, 0.35f, 1.0f }, { 0.55f, 0.0f, 0.9f, 0.4f } };
  if (x <= 0.0f) return 0.0f;
  if (x >= 1.0f) return 1.0f;
  if (curva < 0 || curva >= 3) return x;
  // CubicBezierEasing: acha t com x(t) = x (bissecao), devolve y(t)
  float lo = 0.0f, hi = 1.0f, t = x;
  for (int i = 0; i < 30; i++) { t = (lo + hi) * 0.5f; if (bez(P[curva][0], P[curva][2], t) < x) lo = t; else hi = t; }
  return bez(P[curva][1], P[curva][3], t);
}

float cab_fase(float t, float de, float ate, int curva) {
  float p = (t - de) / (ate - de);
  if (p < 0.0f) p = 0.0f;
  if (p > 1.0f) p = 1.0f;
  return curva == CAB_LINEAR ? p : cab_curva(curva, p);
}

float cab_pop(float p) { return p <= 0.0f ? 0.0f : 1.0f + sinf(p * 3.14159265f) * 0.12f * (1.0f - p); }

static CabPonto unid(float x, float y) { float d = sqrtf(x * x + y * y); CabPonto r = { d ? x / d : 0, d ? y / d : 0 }; return r; }

int cab_contorno(float s, float raio, CabPonto *out, int max) {
  const CabPonto P[3] = { { 0.14f * s, 0.08f * s }, { 0.92f * s, 0.50f * s }, { 0.14f * s, 0.92f * s } };
  const int SEG = 12;
  int n = 0;
  for (int i = 0; i < 3; i++) {
    CabPonto v = P[i], ant = P[(i + 2) % 3], prox = P[(i + 1) % 3];
    CabPonto ua = unid(ant.x - v.x, ant.y - v.y), up = unid(prox.x - v.x, prox.y - v.y);
    CabPonto p1 = { v.x + ua.x * raio, v.y + ua.y * raio }, p2 = { v.x + up.x * raio, v.y + up.y * raio };
    // lado reto ate p1 (o primeiro so comeca nele), depois a curva quadratica p1 -> v -> p2
    for (int k = 0; k <= SEG && n < max; k++) {
      float t = (float)k / SEG, u = 1.0f - t;
      out[n].x = u * u * p1.x + 2 * u * t * v.x + t * t * p2.x;
      out[n].y = u * u * p1.y + 2 * u * t * v.y + t * t * p2.y;
      n++;
    }
  }
  if (n > 0 && n < max) out[n++] = out[0];   // fecha
  return n;
}

float cab_comprimento(const CabPonto *v, int n) {
  float c = 0.0f;
  for (int i = 1; i < n; i++) c += hypotf(v[i].x - v[i - 1].x, v[i].y - v[i - 1].y);
  return c;
}

CabPonto cab_ponto_em(const CabPonto *v, int n, float f) {
  if (n <= 0) { CabPonto z = { 0, 0 }; return z; }
  if (f <= 0.0f) return v[0];
  float alvo = cab_comprimento(v, n) * (f > 1.0f ? 1.0f : f), c = 0.0f;
  for (int i = 1; i < n; i++) {
    float d = hypotf(v[i].x - v[i - 1].x, v[i].y - v[i - 1].y);
    if (c + d >= alvo && d > 0) { float k = (alvo - c) / d; CabPonto p = { v[i - 1].x + (v[i].x - v[i - 1].x) * k, v[i - 1].y + (v[i].y - v[i - 1].y) * k }; return p; }
    c += d;
  }
  return v[n - 1];
}

int cab_evento(CabEngolir *e, int ativa, int tipo, int doToque, int sc, int repete) {
  if (ativa) {
    if (tipo == CAB_EV_TECLA_DESCE) { e->tecla = sc; return CAB_PULA; }
    if (tipo == CAB_EV_TOQUE_DESCE || tipo == CAB_EV_MOUSE_DESCE) { e->toque = 1; return CAB_PULA; }
    if (tipo == CAB_EV_TECLA_SOBE || tipo == CAB_EV_TOQUE_SOBE || tipo == CAB_EV_MOUSE_SOBE || tipo == CAB_EV_PONTEIRO) {
      if (tipo == CAB_EV_TECLA_SOBE && sc == e->tecla) e->tecla = 0;
      if (tipo == CAB_EV_TOQUE_SOBE || (tipo == CAB_EV_MOUSE_SOBE && !doToque)) e->toque = 0;
      return CAB_ENGOLE;
    }
    return CAB_PASSA;
  }
  if (e->tecla && sc == e->tecla) {
    if (tipo == CAB_EV_TECLA_DESCE) { if (repete) return CAB_ENGOLE; e->tecla = 0; return CAB_PASSA; }
    if (tipo == CAB_EV_TECLA_SOBE) { e->tecla = 0; return CAB_ENGOLE; }
  }
  if (e->toque) {
    if (tipo == CAB_EV_TOQUE_DESCE || tipo == CAB_EV_MOUSE_DESCE || tipo == CAB_EV_PONTEIRO) return CAB_ENGOLE;
    if (tipo == CAB_EV_TOQUE_SOBE || (tipo == CAB_EV_MOUSE_SOBE && !doToque)) { e->toque = 0; return CAB_ENGOLE; }
    if (tipo == CAB_EV_MOUSE_SOBE) return CAB_ENGOLE;
  }
  return CAB_PASSA;
}

static void aparar(char *s) {
  size_t n = strlen(s), i = 0;
  while (s[i] == ' ') i++;
  if (i) memmove(s, s + i, n - i + 1);
  n = strlen(s);
  while (n && s[n - 1] == ' ') s[--n] = 0;
}

int cab_credito(const char *s, char *esq, unsigned ne, char *dir, unsigned nd) {
  const char *c = s ? strstr(s, "\xe2\x99\xa5") : NULL;
  if (!c) { snprintf(esq, ne, "%s", s ? s : ""); if (nd) dir[0] = 0; return 0; }
  char a[256], b[256];
  snprintf(a, sizeof a, "%.*s", (int)(c - s), s); snprintf(b, sizeof b, "%s", c + 3);
  aparar(a); aparar(b);
  int arabe = 0;
  for (const unsigned char *p = (const unsigned char *)s; *p && !arabe; p++) arabe = *p == 0xD8 || *p == 0xD9 || *p == 0xDA || *p == 0xDB;
  snprintf(esq, ne, "%s", arabe ? b : a); snprintf(dir, nd, "%s", arabe ? a : b);
  return 1;
}

// Uma batida: cresce depressa e volta devagar (0..1..0)
static float batida(float t, float de) {
  float a = cab_fase(t, de, de + 120, CAB_SAIDA), b = cab_fase(t, de + 120, de + 480, CAB_SUAVE);
  return a * (1.0f - b);
}
CabCredito cab_credito_em(float t) {
  CabCredito c;
  float sobe = cab_fase(t, 1900, 2550, CAB_SAIDA), vai = cab_fase(t, 2850, 3850, CAB_SUAVE);
  float fim = cab_fase(t, 5350, CAB_TOTAL_MS, CAB_SUAVE);
  c.y = 1.05f + (0.945f - 1.05f) * sobe;
  c.y += (0.5f - c.y) * vai;
  // Continua a crescer bem devagar enquanto fica: nunca parado
  c.escala = 0.28f + 0.72f * vai + 0.05f * cab_fase(t, 3850, 5350, CAB_LINEAR) + 0.25f * cab_fase(t, 5350, CAB_TOTAL_MS, CAB_ZOOM);
  c.alfa = sobe * (0.75f + 0.25f * vai) * (1.0f - fim);
  c.coracao = 1.0f + 0.32f * batida(t, 3950) + 0.32f * batida(t, 4600);
  c.luz = vai * (1.0f - fim);
  return c;
}
