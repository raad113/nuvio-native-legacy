// Ver cleanpalavras.h.
#include "cleanpalavras.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const char *const INGLES[] = {
  "fuck", "motherfuck", "shit", "bullshit", "bitch", "bastard", "asshole",
  "cunt", "goddamn", "whore", "slut", "pussy", "nigger", "nigga", "faggot", "wanker", NULL };
static const char *const ARABE[] = {
  "شرموط", "شرموطة", "شرموطه", "قحبة", "قحبه", "منيوك", "منيك", "عرص", "خول",
  "كس امك", "كس أمك", "يلعن", "زب", "طيز",
  // Como as legendas arabes escrevem o palavrao em ingles: o audio diz a palavra de verdade
  "تبا", "سحقا", "اللعنة", "اللعنه", "لعين", "لعينة", "لعينه", "اللعين", "اللعينة", "اللعينه",
  "عاهرة", "عاهره", "العاهرة", "العاهره", "عاهرات", "داعر", "داعرة", "وغد", "الوغد", "اوغاد", NULL };
static const char *const TRACO[] = { "f", "fu", "sh", "b", "bi", "c", "a", "as", "mf", "mother", NULL };

static int letra(uint32_t c) {
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return 1;
  if (c == 0xAA || c == 0xB5 || c == 0xBA) return 1;
  if (c >= 0xC0 && c <= 0x24F) return c != 0xD7 && c != 0xF7;
  if (c >= 0x370 && c <= 0x52F) return c != 0x37E && c != 0x387;
  if (c >= 0x5D0 && c <= 0x5EA) return 1;
  if ((c >= 0x620 && c <= 0x64A) || c == 0x66E || c == 0x66F || (c >= 0x671 && c <= 0x6D3) || c == 0x6D5 ||
      c == 0x6E5 || c == 0x6E6 || c == 0x6EE || c == 0x6EF || (c >= 0x6FA && c <= 0x6FC) || c == 0x6FF) return 1;
  if ((c >= 0x750 && c <= 0x77F) || (c >= 0x8A0 && c <= 0x8C9)) return 1;
  if ((c >= 0xFB50 && c <= 0xFD3D) || (c >= 0xFD50 && c <= 0xFDFB) || (c >= 0xFE70 && c <= 0xFEFC)) return 1;
  if (c >= 0x3040 && c <= 0x9FFF) return 1;
  if (c >= 0xAC00 && c <= 0xD7A3) return 1;
  return 0;
}
static int digito(uint32_t c) { return (c >= '0' && c <= '9') || (c >= 0x660 && c <= 0x669) || (c >= 0x6F0 && c <= 0x6F9); }
static int alnum(uint32_t c) { return letra(c) || digito(c); }
static uint32_t minusc(uint32_t c) {
  if (c >= 'A' && c <= 'Z') return c + 32;
  if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
  return c;
}

// UTF-8 -> pontos de codigo, como o Kotlin limpa: <tags> e {\an8} viram espaco, diacriticos arabes e
// o tatweel saem, أ/إ/آ viram ا, espacos e quebras de linha viram um so, sem espaco nas pontas.
static int limpar(const char *s, uint32_t *o, int max) {
  int n = 0, esp = 1;
  const unsigned char *p = (const unsigned char *)s;
  while (p && *p && n < max) {
    uint32_t c; int k;
    if (*p < 0x80) { c = *p; k = 1; }
    else if ((*p & 0xE0) == 0xC0 && p[1]) { c = ((uint32_t)(*p & 0x1F) << 6) | (p[1] & 0x3F); k = 2; }
    else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { c = ((uint32_t)(*p & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F); k = 3; }
    else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { c = ((uint32_t)(*p & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) | ((uint32_t)(p[2] & 0x3F) << 6) | (p[3] & 0x3F); k = 4; }
    else { c = 0xFFFD; k = 1; }
    if (c == '<' || c == '{') {
      const char *f = strchr((const char *)p, c == '<' ? '>' : '}');
      if (f) { p = (const unsigned char *)f + 1; c = ' '; k = 0; }
    }
    p += k;
    if ((c >= 0x64B && c <= 0x652) || c == 0x640) continue;
    if (c == 0x623 || c == 0x625 || c == 0x622) c = 0x627;
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0xA0) {
      if (!esp && n < max) { o[n++] = ' '; esp = 1; }
      continue;
    }
    o[n++] = c; esp = 0;
  }
  while (n > 0 && o[n - 1] == ' ') n--;
  return n;
}

#define PAL_MAX 64
typedef struct { uint32_t c[48]; int n; } Palavra;
static int lista(const char *extras, Palavra *v, int max) {
  int n = 0;
  for (int i = 0; ARABE[i] && n < max; i++) { v[n].n = limpar(ARABE[i], v[n].c, 48); if (v[n].n) n++; }
  for (const char *p = extras; p && *p && n < max; ) {
    char w[160]; int k = 0;
    while (*p && *p != ',' && *p != '\n' && k < 159) {
      if ((unsigned char)p[0] == 0xD8 && (unsigned char)p[1] == 0x8C) { p += 2; break; }   // ، (virgula arabe)
      w[k++] = *p++;
    }
    if (*p == ',' || *p == '\n') p++;
    w[k] = 0;
    Palavra pa; pa.n = limpar(w, pa.c, 48);
    if (pa.n >= 2) { for (int j = 0; j < pa.n; j++) pa.c[j] = minusc(pa.c[j]); v[n++] = pa; }
  }
  return n;
}

// Casa `pal` (ASCII, minusculo) em t[i..]; devolve o fim ou -1
static int casaAscii(const uint32_t *t, int n, int i, const char *pal) {
  int k = 0;
  for (; pal[k]; k++) if (i + k >= n || minusc(t[i + k]) != (uint32_t)pal[k]) return -1;
  return i + k;
}
static int fronteira(const uint32_t *t, int n, int j) { return j >= n || !alnum(t[j]); }
static int palavraW(uint32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

// Uma palavra que casa comecando em i (a fronteira antes ja foi vista); devolve o fim ou -1.
// A ordem e a do padrao do Kotlin: a primeira alternativa que fecha com fronteira vence.
static int casaEm(const uint32_t *t, int n, int i, const Palavra *ex, int nex) {
  int j;
  for (int k = 0; INGLES[k]; k++)                        // radicais: "fuck" + letras
    if ((j = casaAscii(t, n, i, INGLES[k])) >= 0) { while (j < n && letra(t[j])) j++; if (fronteira(t, n, j)) return j; }
  if ((j = casaAscii(t, n, i, "god")) >= 0 && j < n && (t[j] == ' ' || t[j] == '-')) {   // "god damn"
    while (j < n && (t[j] == ' ' || t[j] == '-')) j++;
    int d = casaAscii(t, n, j, "dam");
    if (d >= 0) { if (d < n && minusc(t[d]) == 'n') d++; while (d < n && palavraW(t[d])) d++; if (fronteira(t, n, d)) return d; }
  }
  if (i == 0 || t[i - 1] != '*') {                       // escondida com estrelas, nao "*suspira*"
    int l = 0;
    while (i + l < n && letra(t[i + l])) l++;
    if (l >= 1 && l <= 10 && i + l < n && t[i + l] == '*') {
      j = i + l;
      while (j < n && (t[j] == '*' || letra(t[j]))) j++;
      if (fronteira(t, n, j)) return j;
    }
  }
  for (int k = 0; TRACO[k]; k++) {                       // escondida com tracos: "f--- off", "sh--"
    j = casaAscii(t, n, i, TRACO[k]);
    if (j < 0 || j + 1 >= n || t[j] != '-' || t[j + 1] != '-') continue;
    while (j < n && t[j] == '-') j++;
    while (j < n && letra(t[j])) j++;
    if (fronteira(t, n, j)) return j;
  }
  for (int k = 0; k < nex; k++) {                        // arabe e as da pessoa, exatas
    int m = 0;
    while (m < ex[k].n && i + m < n && minusc(t[i + m]) == ex[k].c[m]) m++;
    if (m == ex[k].n && fronteira(t, n, i + m)) return i + m;
  }
  return -1;
}

static int porIni(const void *a, const void *b) { long x = ((const CleanMudo *)a)->ini_ms, y = ((const CleanMudo *)b)->ini_ms; return x < y ? -1 : x > y; }

int clean_palavras_mudos(const CleanFrase *v, int n, const char *extras, CleanMudo *out, int max) {
  static const int TMAX = 2048;
  Palavra *ex = malloc(sizeof *ex * PAL_MAX);
  uint32_t *t = malloc(sizeof *t * (size_t)TMAX);
  int m = 0;
  if (!ex || !t) { free(ex); free(t); return 0; }
  int nex = lista(extras, ex, PAL_MAX);
  for (int c = 0; c < n && m < max; c++) {
    int tn = limpar(v[c].texto, t, TMAX), nw = 0;
    int de[32], ate[32];
    for (int i = 0; i < tn && nw < 32; ) {
      int j = (i == 0 || !alnum(t[i - 1])) ? casaEm(t, tn, i, ex, nex) : -1;
      if (j > i) { de[nw] = i; ate[nw] = j; nw++; i = j; } else i++;
    }
    if (!nw) continue;
    long dur = v[c].fim - v[c].ini;
    if (dur <= CLEAN_PAL_LINHA_INTEIRA_MS || tn == 0) { out[m].ini_ms = v[c].ini; out[m].fim_ms = v[c].fim; m++; continue; }
    for (int w = 0; w < nw && m < max; w++) {
      long a = v[c].ini + dur * de[w] / tn - CLEAN_PAL_FOLGA_MS, b = v[c].ini + dur * ate[w] / tn + CLEAN_PAL_FOLGA_MS;
      if (b - a < CLEAN_PAL_MIN_MS) { long meio = (a + b) / 2; a = meio - CLEAN_PAL_MIN_MS / 2; b = a + CLEAN_PAL_MIN_MS; }
      if (a < v[c].ini) { b += v[c].ini - a; a = v[c].ini; }       // dentro da linha, ainda com o minimo
      if (b > v[c].fim) { a -= b - v[c].fim; b = v[c].fim; }
      if (a < v[c].ini) a = v[c].ini;
      out[m].ini_ms = a; out[m].fim_ms = b; m++;
    }
  }
  free(ex); free(t);
  qsort(out, (size_t)m, sizeof *out, porIni);
  int k = 0;                                               // os que se encostam viram um
  for (int i = 0; i < m; i++) {
    if (k && out[i].ini_ms <= out[k - 1].fim_ms) { if (out[i].fim_ms > out[k - 1].fim_ms) out[k - 1].fim_ms = out[i].fim_ms; }
    else out[k++] = out[i];
  }
  return k;
}

int clean_mudo_em(const CleanMudo *v, int n, long pos, long folga) {
  int lo = 0, hi = n;                                      // o primeiro com ini - folga > pos
  while (lo < hi) { int m = (lo + hi) / 2; if (v[m].ini_ms - folga <= pos) lo = m + 1; else hi = m; }
  for (int i = lo - 1; i >= 0 && i >= lo - 2; i--) if (pos < v[i].fim_ms + folga) return 1;
  return 0;
}

int clean_pal_letra(uint32_t c) { return letra(c); }
int clean_pal_utf8(const char *s, uint32_t *c) {
  const unsigned char *p = (const unsigned char *)s;
  if (!p || !*p) return 0;
  if (*p < 0x80) { *c = *p; return 1; }
  if ((*p & 0xE0) == 0xC0 && p[1]) { *c = ((uint32_t)(*p & 0x1F) << 6) | (p[1] & 0x3F); return 2; }
  if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { *c = ((uint32_t)(*p & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F); return 3; }
  if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { *c = ((uint32_t)(*p & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) | ((uint32_t)(p[2] & 0x3F) << 6) | (p[3] & 0x3F); return 4; }
  *c = 0xFFFD; return 1;
}
