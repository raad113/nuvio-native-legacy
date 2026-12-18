// Nuvio Clean Legacy: swear words in subtitles (src/cleanpalavras.c). Cases ported from Nuvio
// Clean's SubtitleProfanityTest.kt.   bash tests/cleanpalavras.sh
#include "../src/cleanpalavras.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static CleanMudo M[2000];
static int mudos1(long a, long b, const char *t) {
  CleanFrase f = { a, b, t };
  return clean_palavras_mudos(&f, 1, "", M, 2000);
}
static int hit(const char *t) { return mudos1(0, 1000, t) > 0; }

static void ingles_e_arabe(void) {
  CleanFrase f[4] = { { 1000, 3500, "Good morning, everyone." }, { 62250, 64000, "<i>What the fuck is that?</i>" },
                      { 70000, 72000, "I grew up in Scunthorpe." }, { 3723004, 3725000, "\xd9\x8a\xd8\xa7 \xd8\xb4\xd8\xb1\xd9\x85\xd9\x88\xd8\xb7" } };
  int n = clean_palavras_mudos(f, 4, "", M, 2000);
  assert(n == 2 && M[0].ini_ms == 62250 && M[1].ini_ms == 3723004);
}
static void palavras_proprias(void) {
  CleanFrase f[2] = { { 1000, 2000, "Oh darn it" }, { 3000, 4000, "Darnell is here" } };
  assert(clean_palavras_mudos(f, 2, "darn, heck", M, 2000) == 1 && M[0].ini_ms == 1000);
  assert(!hit("hello there"));
}
static void estrelas_e_god_damn(void) {
  assert(hit("What the f*** is that?") && hit("Oh, sh*t.") && hit("You motherf***er!"));
  assert(hit("God damn it.") && hit("God-damn it."));
  assert(!hit("*sighs* Good night, Dan.") && !hit("God, Dan, you scared me."));
}
static void arabe_do_ingles(void) {
  assert(hit("\xd8\xaa\xd8\xa8\xd8\xa7\xd9\x8b \xd9\x84\xd9\x83!"));                          // تباً لك!
  assert(hit("\xd8\xa7\xd9\x84\xd9\x84\xd8\xb9\xd9\x86\xd8\xa9\xd8\x8c \xd9\x84\xd9\x82\xd8\xaf"));  // اللعنة، لقد
  assert(hit("\xd8\xa3\xd9\x8a\xd9\x87\xd8\xa7 \xd8\xa7\xd9\x84\xd9\x88\xd8\xba\xd8\xaf"));          // أيها الوغد
  assert(hit("\xd9\x8a\xd8\xa7 \xd8\xa7\xd8\xa8\xd9\x86 \xd8\xa7\xd9\x84\xd8\xb9\xd8\xa7\xd9\x87\xd8\xb1\xd8\xa9")); // يا ابن العاهرة
  assert(!hit("\xd8\xaa\xd8\xa8\xd8\xa7\xd8\xb1\xd9\x83 \xd8\xa7\xd9\x84\xd9\x84\xd9\x87"));         // تبارك الله
  assert(!hit("\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7\xd9\x8b \xd8\xa8\xd9\x83"));                // مرحباً بك
  assert(hit("\xd8\xaa\xd9\x80\xd8\xa8\xd9\x80\xd8\xa7"));                                           // تـبـا (tatweel)
}
static void tracos(void) {
  assert(hit("F--- off!") && hit("Get out, sh--."));
  assert(!hit("I was-- I was going to say") && !hit("Wait -- what?"));
}
static void tempo_da_palavra(void) {
  assert(mudos1(0, 5000, "Well, I have to say that was really fucking good") == 1 && M[0].ini_ms >= 3000 && M[0].fim_ms <= 5000);
  assert(mudos1(0, 6000, "Shit, I told you this a hundred times already, you bastard") == 2);
  assert(mudos1(1000, 2800, "Oh shit, run!") == 1 && M[0].ini_ms == 1000 && M[0].fim_ms == 2800);
  assert(mudos1(0, 4000, "- Are you coming with us tonight? - No, fuck off.") == 1 && M[0].ini_ms >= 2000);
}
static void dentro_da_linha(void) {
  CleanFrase f[5] = { { 0, 5000, "Well, I have to say that was really fucking good" },
                      { 10000, 16000, "Shit, I told you this a hundred times already, you bastard" },
                      { 20000, 23000, "Fuck!" }, { 30000, 34000, "What the f***ing hell were you thinking?" },
                      { 40000, 44000, "\xd9\x82\xd9\x84\xd8\xaa \xd9\x84\xd9\x83 \xd8\xa3\xd9\x84\xd9\x81 \xd9\x85\xd8\xb1\xd8\xa9 \xd9\x8a\xd8\xa7 \xd9\x88\xd8\xba\xd8\xaf" } };
  int n = clean_palavras_mudos(f, 5, "", M, 2000);
  assert(n == 6);
  for (int i = 0; i < n; i++) {
    int ok = 0;
    for (int k = 0; k < 5; k++) if (M[i].ini_ms >= f[k].ini && M[i].ini_ms < f[k].fim) { assert(M[i].fim_ms <= f[k].fim); ok = 1; }
    assert(ok && M[i].fim_ms - M[i].ini_ms >= 700);
  }
}
static void latim1_e_busca(void) {
  assert(!hit("Caf\xc3\xa9 au lait, s'il vous pla\xc3\xaet"));
  // 600 lines with a word each: sorted list, lookups by time
  static CleanFrase f[600]; static char txt[600][40];
  for (int i = 0; i < 600; i++) { snprintf(txt[i], 40, "oh shit %d", i); f[i] = (CleanFrase){ i * 5000L, i * 5000L + 1500, txt[i] }; }
  int n = clean_palavras_mudos(f, 600, "", M, 2000);
  assert(n == 600);
  assert(clean_mudo_em(M, n, 2995000 + 700, 0) && !clean_mudo_em(M, n, 2995000 + 3000, 0) && clean_mudo_em(M, n, 2995000 + 1600, 250));
}

int main(void) {
  ingles_e_arabe(); palavras_proprias(); estrelas_e_god_damn(); arabe_do_ingles(); tracos(); tempo_da_palavra();
  dentro_da_linha(); latim1_e_busca();
  printf("ok: cleanpalavras (8 tests)\n");
  return 0;
}
