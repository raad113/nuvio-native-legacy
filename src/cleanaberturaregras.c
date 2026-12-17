// Ver cleanaberturaregras.h.
#include "cleanaberturaregras.h"
#include <math.h>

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
