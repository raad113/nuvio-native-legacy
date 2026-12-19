// Nuvio Clean Legacy: the skip rules (src/cleanregras.c), the same as Nuvio Clean's
// CleanStreamRules.kt. No network, no SDL.
//
//   bash tests/cleanregras.sh
#include "../src/cleanregras.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *JSON =
  "{\"skips\":[{\"id\":\"a\",\"startMs\":2000,\"endMs\":5000,\"channel\":\"both\",\"category\":\"sex\",\"severity\":\"high\",\"durationMs\":7200000}],"
  "\"pending\":[{\"id\":\"b\",\"startMs\":9000,\"endMs\":9500,\"channel\":\"audio\",\"category\":\"language\",\"severity\":\"high\"},"
  "{\"id\":\"c\",\"startMs\":20000,\"endMs\":25000,\"channel\":\"video\",\"category\":\"nudity\",\"severity\":\"medium\",\"forChildren\":false,\"disputed\":true}]}";

static CleanItem cena(long a, long b) { CleanItem c; memset(&c, 0, sizeof c); c.ini_ms = a; c.fim_ms = b; c.confirmada = 1; c.criancas = 1; return c; }

static void extrai_skips_e_pending(void) {
  CleanItem v[8]; int n = clean_extrair(JSON, v, 8);
  assert(n == 3);
  assert(v[0].confirmada == 1 && v[1].confirmada == 0 && v[2].confirmada == 0);
  assert(v[0].audio == 0 && v[1].audio == 1 && v[2].audio == 0);
  assert(v[0].criancas == 1 && v[1].criancas == 1 && v[2].criancas == 0);
  assert(v[0].disputada == 0 && v[1].disputada == 0 && v[2].disputada == 1);
  assert(v[0].dur_ms == 7200000 && !strcmp(v[0].categoria, "sex") && !strcmp(v[2].severidade, "medium"));
}
static void json_ruim(void) {
  CleanItem v[4];
  assert(clean_extrair("oops", v, 4) == -1);
  assert(clean_extrair("{}", v, 4) == 0);
  assert(clean_extrair("{\"skips\":[{\"startMs\":5000,\"endMs\":5000}]}", v, 4) == 0);
}
static void margem(void) {
  CleanItem v[1] = { cena(10000, 20000) }; long d = 0;
  assert(clean_cena_ativa(v, 1, 9000, 1.0, 0, 0, &d) == 0);
  assert(clean_cena_ativa(v, 1, 8999, 1.0, 0, 0, &d) == -1);
  assert(clean_cena_ativa(v, 1, 20699, 1.0, 0, 0, &d) == 0);
  assert(d == 21050);
  assert(clean_cena_ativa(v, 1, 20700, 1.0, 0, 0, &d) == -1);
}
static void encadeia(void) {
  CleanItem v[2] = { cena(10000, 20000), cena(21000, 30000) }; long d = 0;
  assert(clean_cena_ativa(v, 2, 15000, 1.0, 1, 0, &d) == 0);
  assert(d == 31050);
}
static void fim_do_filme(void) {
  CleanItem v[1] = { cena(100000, 200000) }; long d = 0;
  assert(clean_cena_ativa(v, 1, 150000, 1.0, 1, 199000, &d) == 0);
  assert(d == 198000);
  // Ja depois do ponto preso (199 s - 1 s): nada de pular para tras
  assert(clean_cena_ativa(v, 1, 198500, 1.0, 1, 199000, &d) == -1);
}
static void infantil_e_adulto(void) {
  CleanItem p = cena(10000, 20000); p.confirmada = 0; p.criancas = 0;
  CleanItem q = cena(40000, 50000); q.disputada = 1;
  CleanItem v[2] = { p, q }; long d = 0;
  assert(clean_cena_ativa(v, 2, 15000, 1.0, 1, 0, &d) == -1);
  assert(clean_cena_ativa(v, 2, 15000, 1.0, 0, 0, &d) == 0);
  assert(clean_cena_ativa(v, 2, 45000, 1.0, 1, 0, &d) == 1);
  assert(clean_cena_ativa(v, 2, 45000, 1.0, 0, 0, &d) == -1);
}
static void mudo(void) {
  CleanItem a = cena(5000, 5500); a.audio = 1;
  CleanItem s = cena(10000, 20000);
  CleanItem v[2] = { a, s }; long d = 0;
  assert(clean_mudo_ativo(v, 2, 4000, 1.0) == 1);
  assert(clean_mudo_ativo(v, 2, 6199, 1.0) == 1);   // end + 1 s - 0.3 s
  assert(clean_mudo_ativo(v, 2, 6200, 1.0) == 0);
  assert(clean_mudo_ativo(v, 2, 15000, 1.0) == 0);   // a scene doesn't mute
  assert(clean_cena_ativa(v, 2, 5000, 1.0, 1, 0, &d) == -1);   // a word isn't a scene
  // A word marked by one viewer only (forChildren false) is still muted on children's profiles
  v[0].confirmada = 0; v[0].criancas = 0;
  assert(clean_mudo_ativo(v, 2, 5000, 1.0) == 1);
}
static void escala_quadros(void) {
  double r = 25.0 / 23.976;
  assert(fabs(clean_escala(7200.0 * r, 7200.0) - r) < 1e-9);
  assert(clean_escala(7200.0, 7300.0) == 1.0);
  assert(clean_escala(0.0, 7200.0) == 1.0);
  assert(clean_escala(7200.0, 0.0) == 1.0);
  CleanItem v[1] = { cena(100000, 110000) }; long d = 0;
  // 100000 * r = 104270.9...; with the 1 s margin the scene is active from about 103271
  assert(clean_cena_ativa(v, 1, 103272, r, 1, 0, &d) == 0);
  assert(clean_cena_ativa(v, 1, 103269, r, 1, 0, &d) == -1);
}

static void impressao_digital(void) {
  const char *j = "{\"skips\":[{\"startMs\":455374,\"endMs\":459374,\"refId\":\"8250fa053ad5fd8f\"}],"
                  "\"pending\":[{\"startMs\":508509,\"endMs\":512512},{\"startMs\":600000,\"endMs\":601000,\"refId\":\"XYZ\"},"
                  "{\"startMs\":700000,\"endMs\":701000,\"refId\":\"8250FA053AD5FD8F\"}]}";
  CleanItem v[4];
  assert(clean_extrair(j, v, 4) == 4);
  assert(!strcmp(v[0].ref_id, "8250fa053ad5fd8f"));
  assert(v[1].ref_id[0] == 0 && v[2].ref_id[0] == 0 && v[3].ref_id[0] == 0);
}
// --- Shared AI scenes (aiScenes) ---
static CleanItem ia(long a, long b, const char *kind) { CleanItem c = cena(a, b); c.ia = 1; c.confirmada = 0; snprintf(c.categoria, sizeof c.categoria, "%s", kind); return c; }
static void ia_ler(void) {
  const char *j = "{\"skips\":[],\"aiScenes\":[{\"refId\":\"8250fa053ad5fd8f\",\"startMs\":50000,\"endMs\":60000,\"kind\":\"sex\"},"
    "{\"refId\":\"8250fa053ad5fd8f\",\"startMs\":10000,\"endMs\":12000,\"kind\":\"kissing\"},"
    "{\"refId\":\"nothex\",\"startMs\":1,\"endMs\":2,\"kind\":\"nudity\"},"
    "{\"refId\":\"8250fa053ad5fd8f\",\"startMs\":70000,\"endMs\":72000,\"kind\":\"violence\"}]}";
  CleanItem v[8]; int n = clean_ia_extrair(j, v, 8);
  assert(n == 2 && v[0].ini_ms == 10000 && !strcmp(v[0].categoria, "kissing") && v[0].ia == 1 && v[1].ini_ms == 50000);
  assert(!strcmp(v[0].ref_id, "8250fa053ad5fd8f") && v[0].srv_ini == 10000 && v[0].srv_fim == 12000);
  CleanItem w[4]; assert(clean_extrair(JSON, w, 4) == 3 && w[0].srv_ini == 2000 && w[0].ia == 0);
}
static void ia_adulto_cobre(void) {
  CleanItem v[1] = { ia(100000, 110000, "nudity") }; long fim = 0, d = 0;
  assert(clean_coberta(v, 1, 100000, 0, NULL, &fim) == 0);
  assert(clean_cena_ativa(v, 1, 100000, 1.0, 0, 0, &d) == -1);
  assert(clean_coberta(v, 1, 200000, 0, NULL, &fim) == -1);
}
static void ia_crianca(void) {
  CleanItem v[2] = { ia(100000, 110000, "kissing"), ia(200000, 210000, "nudity") }; long fim = 0, d = 0;
  assert(clean_cena_ativa(v, 2, 100000, 1.0, 1, 0, &d) == 0 && d == 110000 + CLEAN_MARGEM_MS + CLEAN_POUSO_MS);
  assert(clean_coberta(v, 2, 100000, 1, NULL, &fim) == -1);
  assert(clean_cena_ativa(v, 2, 200000, 1.0, 1, 0, &d) == -1);
  assert(clean_coberta(v, 2, 200000, 1, NULL, &fim) == 1);
}
static void ia_sob_cena(void) {
  CleanItem v[2] = { cena(100000, 110000), ia(105000, 120000, "nudity") }; long fim = 0;
  assert(clean_coberta(v, 2, 106000, 0, NULL, &fim) == -1);
  assert(clean_coberta(v, 2, 112000, 0, NULL, &fim) == 1);
}
static void ia_meio(void) {
  CleanItem v[1] = { ia(100000, 120000, "sex") }; long fim = 0;
  assert(clean_coberta(v, 1, 115000, 0, NULL, &fim) == 0 && fim == 120000 + CLEAN_MARGEM_MS - CLEAN_MARGEM_FIM_MS);
}
static void ia_dispensada(void) {
  CleanItem v[1] = { ia(100000, 120000, "sex") }; long fim = 0; unsigned char d[1] = { 1 };
  assert(clean_coberta(v, 1, 110000, 0, d, &fim) == -1);
}

// --- this TV's own AI scenes (from the screen, ia = 2): covered on every profile, never skipped ---
static void ia_desta_tv(void) {
  CleanItem v[2] = { ia(100000, 110000, "kissing"), ia(200000, 210000, "sex") }; long fim = 0, d = 0;
  v[0].ia = 2; v[1].ia = 2;
  assert(clean_cena_ativa(v, 2, 100000, 1.0, 1, 0, &d) == -1);   // children: nothing is skipped from the screen
  assert(clean_coberta(v, 2, 100000, 1, NULL, &fim) == 0);       // ...it is covered instead, kissing too
  assert(clean_coberta(v, 2, 205000, 0, NULL, &fim) == 1);       // adults: covered
}

// Editor mode: an AI kind becomes the mark the app sends (kissing = sex/low, as Nuvio Clean)
static void ia_marca_do_editor(void) {
  const char *c = NULL, *v = NULL;
  assert(clean_ia_marca("kissing", &c, &v) && !strcmp(c, "sex") && !strcmp(v, "low"));
  assert(clean_ia_marca("nudity", &c, &v) && !strcmp(c, "nudity") && !strcmp(v, "medium"));
  assert(clean_ia_marca("sex", &c, &v) && !strcmp(c, "sex") && !strcmp(v, "high"));
  assert(!clean_ia_marca("violence", &c, &v) && !clean_ia_marca(NULL, &c, &v));
}

int main(void) {
  impressao_digital(); ia_marca_do_editor();
  ia_ler(); ia_adulto_cobre(); ia_crianca(); ia_sob_cena(); ia_meio(); ia_dispensada(); ia_desta_tv();
  extrai_skips_e_pending(); json_ruim(); margem(); encadeia(); fim_do_filme();
  infantil_e_adulto(); mudo(); escala_quadros();
  printf("ok: cleanregras (17 tests)\n");
  return 0;
}
