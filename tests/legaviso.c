// An add-on that sends a one-line notice instead of a subtitle (owner's log, 30 Dec 2026): another one is used.
// Linux only (ld --wrap):   bash tests/legaviso.sh
#include "addons.h"
#include "faixas.h"
#include "legenda.h"
#include "legsync.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static double dur = 3000; static char toast[300]; static int toasts, baixou[8];
double __wrap_video_duracao(void) { return dur; }
int __wrap_player_aberto(void) { return 1; }
void __wrap_player_toast_ex(const char *t, unsigned ms, const char *i, int a) { (void)ms; (void)i; (void)a; toasts++; snprintf(toast, sizeof toast, "%s", t); }
char *__wrap_rede_baixar_bin(const char *url, int s, long *n) {
  char *r; size_t k = 0; (void)s;
  baixou[url[strlen(url) - 1] - '0']++;
  if (strstr(url, "falha")) return NULL;
  if (strstr(url, "vazia")) { *n = 13; return strdup("<html></html>"); }
  if (strstr(url, "aviso")) r = strdup("1\n00:00:01,000 --> 00:01:00,000\nDaily limit reached. See https://x.test/key=SECRET for more\n");
  else { r = malloc(60000);
    for (int i = 0; i < 400; i++) k += (size_t)sprintf(r + k, "%d\n00:%02d:%02d,000 --> 00:%02d:%02d,900\nline %d\n\n", i + 1, i * 4 / 60, i * 4 % 60, i * 4 / 60, i * 4 % 60 + 1, i); }
  *n = (long)strlen(r); return r;
}
static Legenda leg(const char *prov, const char *idioma, const char *url, const char *arq) {
  Legenda l; memset(&l, 0, sizeof l);
  snprintf(l.provedor, sizeof l.provedor, "%s", prov); snprintf(l.idioma, sizeof l.idioma, "%s", idioma);
  snprintf(l.url, sizeof l.url, "%s", url); snprintf(l.arquivo, sizeof l.arquivo, "%s", arq); snprintf(l.id, sizeof l.id, "%s", url);
  return l;
}
static void quadros(void) { for (int i = 0; i < 40; i++) { faixas_atualizar(1.f / 60, SDL_GetTicks()); usleep(5000); } }
int main(void) {
  char t[161];
  Legenda v[5] = { leg("PRO", "ara", "http://a/aviso0", ""), leg("PRO", "ara", "http://a/aviso1", ""),
                   leg("Other", "eng", "http://b/ok2", ""), leg("Other", "ara", "http://b/ok3", ""),
                   leg("Third", "ara", "http://c/aviso4", "Film.forced.srt") };
  SDL_Init(SDL_INIT_TIMER);
  addons_shot_legendas(v, 5); faixas_reiniciar();
  faixas_escolher_externa(&v[0]); quadros();
  assert(toasts == 1 && baixou[3] == 1);                 // the other add-on's Arabic one
  assert(!baixou[1] && !baixou[2]);                      // not the same add-on, not another language
  assert(!legenda_aviso(t, sizeof t));
  assert(!strstr(toast, "SECRET"));
  // a real forced subtitle of one line stays
  faixas_escolher_externa(&v[4]); quadros(); assert(toasts == 1 && legenda_aviso(t, sizeof t));
  assert(!strstr(t, "SECRET") && !strstr(t, "http") && strstr(t, "Daily limit reached."));
  // nothing else in the language: says so once, with the add-on's words
  addons_shot_legendas(v, 2); faixas_reiniciar();
  faixas_escolher_externa(&v[0]); quadros();
  assert(toasts <= 3 && strstr(toast, "Daily limit reached.") && !strstr(toast, "SECRET"));
  // a short clip may really have one line
  { int antes = toasts; dur = 120; addons_shot_legendas(v, 4); faixas_reiniciar(); faixas_escolher_externa(&v[0]); quadros(); assert(toasts == antes); }
  // one that doesn't download at all, or comes as a web page (owner's log, 31 Dec 2026): the next add-on's is used
  { Legenda f[4] = { leg("PRO", "ara", "http://a/falha5", ""), leg("PRO", "ara", "http://a/ok6", ""), leg("Fourth", "ara", "http://d/ok7", ""), leg("Fifth", "ara", "http://e/vazia1", "") };
    int antes = toasts, b7 = baixou[7]; dur = 3000; addons_shot_legendas(f, 4); faixas_reiniciar();
    faixas_escolher_externa(&f[0]); quadros();
    assert(toasts == antes + 1 && baixou[7] == b7 + 1 && baixou[6] == 0 && !legenda_falhou(NULL));
    faixas_reiniciar(); faixas_escolher_externa(&f[3]); quadros();
    assert(toasts == antes + 2 && !legenda_falhou(NULL)); }
  printf("ok: legaviso\n"); fflush(stdout); _exit(0);
}
