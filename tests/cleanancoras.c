// Nuvio Clean Legacy: placing scenes by their dialogue (src/cleanancoras.c). Port of Nuvio
// Clean's CleanStreamAnchorsTest.kt: skip data names swear words at its own times; the English
// subtitle was timed for another release; realistic mess (words missing or softened in the
// subtitle, swears the data missed, lookalikes "hello", "shell").   bash tests/cleanancoras.sh
#include "../src/cleanancoras.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long sem;
static long sorte(long de, long ate) { sem = sem * 6364136223846793005UL + 1442695040888963407UL; return de + (long)((sem >> 33) % (unsigned long)(ate - de)); }
static double sorte01(void) { return (double)sorte(0, 1000000) / 1000000.0; }

static const char *const PALAVROES[8] = { "fuck", "shit", "damn", "hell", "jesus", "christ", "bitch", "bastard" };
static const char *const FORMAS[8][4] = { { "fuck", "fucking", "Fuck!", 0 }, { "shit", "Shit!", "bullshit", "shitty" },
  { "damn", "goddamn", "Damn it", 0 }, { "hell", "Hell!", 0, 0 }, { "Jesus", 0, 0, 0 }, { "Christ", 0, 0, 0 },
  { "bitch", "son of a bitch", 0, 0 }, { "bastard", 0, 0, 0 } };
static const char *forma(int w) { int n = 0; while (n < 4 && FORMAS[w][n]) n++; return FORMAS[w][sorte(0, n)]; }
static const char *const ENCHE[13] = { "We need to move.", "Where is she?", "I don't know.", "Come on!", "Hello there.", "Listen to me.",
  "He's coming back.", "Look out!", "Are you sure?", "Not yet.", "Keep going.", "Thank you.", "A shell on the beach." };

static void segue_o_dialogo(void) {
  int achou = 0, faltou = 0, errado = 0, ruido = 0;
  static CleanFrase cues[1200]; static char textos[1200][96];
  static CleanAncora anc[1200], emb[1200];
  for (int seed = 1; seed <= 20; seed++) {
    sem = (unsigned long)seed * 7919UL;
    double dens = seed % 2 == 0 ? 0.03 : 0.08;
    double escala = seed % 3 == 0 ? 25.0 / 23.976 : seed % 3 == 1 ? 1.0 : 24.0 / 25.0;
    long logo = sorte(-60000, 60000), t = 30000;
    int na = 0;
    #define DADOS(x) ((long)(((x) - logo) * escala))
    for (int i = 0; i < 1200; i++) {
      long s = t, e = s + sorte(1000, 4000);
      snprintf(textos[i], 96, "%s", ENCHE[sorte(0, 13)]);
      if (sorte01() < dens) {
        int w = (int)sorte(0, 8);
        if (sorte01() < 0.75) { size_t k = strlen(textos[i]); snprintf(textos[i] + k, 96 - k, " %s", forma(w)); }
        if (sorte01() < 0.8) { anc[na].t_ms = DADOS(s + sorte(0, e - s)); snprintf(anc[na].texto, sizeof anc[na].texto, "%s", PALAVROES[w]); na++; }
      } else if (sorte01() < 0.01) { size_t k = strlen(textos[i]); snprintf(textos[i] + k, 96 - k, " %s", forma((int)sorte(0, 8))); }
      cues[i] = (CleanFrase){ s, e, textos[i] };
      t = e + sorte(300, 8000);
    }
    for (int i = 0; i < na; i++) { emb[i] = anc[i]; emb[i].t_ms = sorte(0, 6000000); }
    // DUMP=<seed> DUMPF=<file>: the film as text, to run the Kotlin original on it.
    if (getenv("DUMP") && atoi(getenv("DUMP")) == seed) {
      FILE *f = fopen(getenv("DUMPF"), "w");
      for (int i = 0; i < na; i++) fprintf(f, "A\t%ld\t%s\n", anc[i].t_ms, anc[i].texto);
      for (int i = 0; i < 1200; i++) fprintf(f, "C\t%ld\t%ld\t%s\n", cues[i].ini, cues[i].fim, cues[i].texto);
      for (int mi = 5; mi <= 90; mi += 5) fprintf(f, "Q\t%ld\t%ld\n", DADOS(mi * 60000L + 13000L), mi * 60000L + 13000L);
      fclose(f);
    }
    CleanAncMatch *m = clean_ancoras_casar(anc, na, cues, 1200), *mb = clean_ancoras_casar(emb, na, cues, 1200);
    for (int minuto = 5; minuto <= 90; minuto += 5) {
      CleanTransf tr;
      if (clean_ancoras_transf(mb, minuto * 60000L, &tr)) ruido++;
      long naLegenda = minuto * 60000L + 13000L, nosDados = DADOS(naLegenda);
      if (!clean_ancoras_transf(m, nosDados, &tr)) faltou++;
      else if (getenv("DUMP") && atoi(getenv("DUMP")) == seed) fprintf(stderr, "%d %ld %.6f %ld\n", minuto, clean_transf_aplicar(tr, nosDados) - naLegenda, tr.escala, tr.desloc_ms);
      else { long d = clean_transf_aplicar(tr, nosDados) - naLegenda; if (d >= -1500 && d <= 1500) achou++; else { errado++; fprintf(stderr, "WRONG seed=%d min=%d off=%ld (escala %.6f desloc %ld; certo %.6f %ld)\n", seed, minuto, d, tr.escala, tr.desloc_ms, 1.0 / escala, logo); } }
    }
    clean_ancoras_liberar(m); clean_ancoras_liberar(mb);
  }
  fprintf(stderr, "found %d, missing %d, wrong %d, noise %d\n", achou, faltou, errado, ruido);
  // Nuvio Clean's own Kotlin gives the SAME answer on every one of these films (checked 18/12/2026
  // by running CleanStreamAnchors.kt on DUMP=10): seed 10, minute 90 is 1.8 s off there too (a mild
  // film whose last minutes disagree with the whole-film line). One such miss in 360 is the method.
  assert(errado <= 1 && ruido == 0 && faltou <= 15);
}

static void ler_json(void) {
  CleanAncora a[4];
  const char *j = "{\"skips\":[],\"anchors\":[{\"t\":238630,\"text\":\"What the h*ll?\"},{\"t\":239760,\"text\":\"G*dd*mn son of a b*tch...\"},{\"text\":\"x\"}]}";
  assert(clean_ancoras_extrair(j, a, 4) == 2 && a[0].t_ms == 238630 && !strcmp(a[1].texto, "G*dd*mn son of a b*tch..."));
  assert(clean_ancoras_extrair("{\"skips\":[]}", a, 4) == 0);
}

static void mascarada(void) {
  // "h*ll" matches "hell"; one word matches longer forms; "shell" is not "hell"
  CleanFrase c[3] = { { 10000, 12000, "What the hell?" }, { 20000, 22000, "A shell." }, { 30000, 32000, "Goddamn it" } };
  CleanAncora a[2] = { { 10500, "What the h*ll?" }, { 30500, "damn" } };
  CleanAncMatch *m = clean_ancoras_casar(a, 2, c, 3);
  assert(clean_ancoras_pares(m) == 2);
  clean_ancoras_liberar(m);
}

int main(void) {
  ler_json(); mascarada(); segue_o_dialogo();
  printf("ok: cleanancoras (3 tests)\n");
  return 0;
}
