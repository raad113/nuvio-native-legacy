// The same account collections twice: the second time costs nothing and changes nothing; any difference is read.
#include "colfileiras.h"
#include "colecoes.h"
#include "fileiras.h"
#include "addons.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static unsigned versao = 1;
static const char *base = "https://one.example";
static int sumiu;
const char *addons_base_por_id(const char *id) { (void)id; return base; }
int addons_n(void) { return 1; }
int addons_base_desligada(const char *b) { (void)b; return 0; }
const char *addons_base(int i) { (void)i; return base; }
const char *addons_id_manifesto(int i) { (void)i; return "addon.demo"; }
void addons_catalogo_chave(const char *id, const char *b, const char *type, const char *catalog, char *dst, unsigned size) {
  (void)b; snprintf(dst, size, "%s_%s_%s", id, type, catalog);
}
unsigned addons_versao(void) { return versao; }
int addons_travar_lista(unsigned v, int p) { (void)v; (void)p; return 1; }
void addons_destravar_lista(void) {}
const char *sessao_usuario(void) { return "account-A"; }
char *dados_caminho(char *dst, unsigned n, const char *nome) { snprintf(dst, n, "%s/%s", getenv("NV_T_DIR"), nome); return dst; }
int dados_gravar(const char *nome, const char *texto) { (void)nome; (void)texto; return 1; }
static int ausente(const char *id, const char *b) { (void)b; return sumiu && !strcmp(id, "addon.7"); }
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static char *monta(const char *ultimo) {
  char *s = malloc(600000); int k = sprintf(s, "{\"collections\":[");
  for (int g = 0, p = 0; g < 9; g++) {
    k += sprintf(s + k, "%s{\"id\":\"c%d\",\"title\":\"Group %d\",\"folders\":[", g ? "," : "", g, g);
    for (int i = 0; i < 27; i++, p++)
      k += sprintf(s + k, "%s{\"id\":\"f%d\",\"title\":\"%s %d\",\"coverImageUrl\":\"https://x.example/%d.jpg\",\"sources\":["
        "{\"addonId\":\"addon.%d\",\"type\":\"movie\",\"catalogId\":\"a%d\"},{\"addonId\":\"addon.demo\",\"type\":\"series\",\"catalogId\":\"b%d\"}]}",
        i ? "," : "", p, p == 242 ? ultimo : "Folder", p, p, p % 11, p, p);
    k += sprintf(s + k, "]}");
  }
  sprintf(s + k, "]}");
  return s;
}
int main(void) {
  char *a = monta("Folder"), *igual = strdup(a), *b = monta("Foldes");
  fil_definir_perfil(1);
  double t0 = ms(); assert(colfileiras_receber(a) == 243); double cheio = ms() - t0;
  assert(col_n() == 243 && !strcmp(col_folder(0)->sources[0].base, "https://one.example"));
  unsigned r = col_revisao();
  t0 = ms(); assert(colfileiras_receber(igual) == 243); double segunda = ms() - t0;
  fprintf(stderr, "243 folders: first %.2f ms, same text again %.2f ms\n", cheio, segunda);
  assert(col_revisao() == r && col_n() == 243);
  assert(segunda < cheio / 3);
  // one letter in the last folder
  assert(colfileiras_receber(b) == 243 && col_revisao() != r && !strcmp(col_folder(242)->title, "Foldes 242"));
  assert(colfileiras_receber(a) == 243 && !strcmp(col_folder(242)->title, "Folder 242"));
  // what really happens at the start: the addon list and the pinned lists are applied in between (3.1.8 read all again)
  versao++; { ColFolder x; ColSource so; memset(&x, 0, sizeof x); memset(&so, 0, sizeof so);
    strcpy(x.id, "lista_trakt_1"); strcpy(x.title, "Mine"); x.sources = &so; x.nSources = 1; col_extra_definir(&x, 1); }
  assert(col_n() == 244);
  t0 = ms(); assert(colfileiras_receber(igual) == 243); double comExtra = ms() - t0;
  fprintf(stderr, "same text after the start's other changes %.2f ms\n", comExtra);
  assert(comExtra < cheio / 3 && col_n() == 244 && !strcmp(col_folder(243)->title, "Mine"));
  col_extra_definir(NULL, 0); assert(col_n() == 243);
  // an addon moved to another address: the sources must follow it
  base = "https://two.example"; versao++; r = col_revisao();
  colfileiras_receber(a); assert(col_revisao() != r); assert(!strcmp(col_folder(0)->sources[0].base, "https://two.example"));
  // an addon removed, then installed again: its sources come back
  int antes = col_folder(7)->nSources;
  sumiu = 1; col_podar_fontes_addon(ausente); assert(col_folder(7)->nSources == antes - 1);
  sumiu = 0; colfileiras_receber(a); assert(col_folder(7)->nSources == antes);
  // another profile and back
  col_esquecer_perfil(); assert(col_n() == 0);
  assert(colfileiras_receber(a) == 243 && col_n() == 243);
  // a broken answer keeps what is there, and the good one is still read after it
  colfileiras_receber("{\"collections\":[{\"id\":\"bad\"}]}"); assert(col_n() == 243);
  assert(colfileiras_receber(b) == 243 && !strcmp(col_folder(242)->title, "Foldes 242"));
  fprintf(stderr, "colecoes_igual: ok\n");
  return 0;
}
