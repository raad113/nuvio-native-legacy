// Nuvio Clean Legacy: the AI on the TV, C side (reading the Kotlin state).   bash tests/iatv.sh
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "iatv.h"

static void le_o_estado(void) {
  IaTvEstado e;
  const char *j = "{\"e\":3,\"p\":-1,\"c\":[{\"a\":4001,\"b\":7000,\"k\":\"nudity\"},{\"a\":13001,\"b\":17000,\"k\":\"kissing\"}],"
    "\"s\":[{\"a\":4001,\"b\":7000,\"k\":\"nudity\",\"m\":0.91,\"f\":2},{\"a\":13001,\"b\":17000,\"k\":\"kissing\",\"m\":0.8,\"f\":3}],\"r\":\"12 pictures\"}";
  assert(iatv_ler(j, &e) == 0);
  assert(e.estado == IATV_VENDO && e.progresso == -1 && e.nc == 2 && e.ns == 2);
  assert(e.cobrir[0].ini_ms == 4001 && e.cobrir[0].fim_ms == 7000 && !strcmp(e.cobrir[0].tipo, "nudity"));
  assert(e.cenas[1].fotos == 3 && e.cenas[1].pico > 0.79f && e.cenas[1].pico < 0.81f);
  assert(!strcmp(e.relato, "12 pictures"));
  assert(iatv_ler("not json", &e) == -1 && e.estado == IATV_DESLIGADA && e.nc == 0);
  assert(iatv_ler("{\"e\":1,\"p\":34,\"c\":[],\"s\":[]}", &e) == 0 && e.estado == IATV_BAIXANDO && e.progresso == 34);
  // Unknown kinds are left out
  assert(iatv_ler("{\"e\":3,\"c\":[{\"a\":1,\"b\":2,\"k\":\"violence\"}],\"s\":[]}", &e) == 0 && e.nc == 0);
}

static void vira_itens(void) {
  IaTvEstado e;
  assert(iatv_ler("{\"e\":3,\"c\":[{\"a\":4001,\"b\":7000,\"k\":\"nudity\"},{\"a\":9000,\"b\":8000,\"k\":\"sex\"}],\"s\":[]}", &e) == 0);
  CleanItem v[4]; int n = iatv_itens(&e, v, 4);
  assert(n == 1 && v[0].ia == 2 && v[0].ini_ms == 4001 && v[0].fim_ms == 7000 && !strcmp(v[0].categoria, "nudity") && !v[0].audio);
}

static void linha_do_player(void) {
  IaTvEstado e; memset(&e, 0, sizeof e); int num = 0;
  e.estado = IATV_VENDO; e.ns = 2;
  assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: vendo · %d cenas achadas") && num == 2);
  e.estado = IATV_BAIXANDO; e.progresso = 34;
  assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: baixando %d %%") && num == 34);
  e.estado = IATV_COMECANDO; assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: começando"));
  e.estado = IATV_TROPECOU; assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: pausada neste filme (ele estava travando)"));
  e.estado = IATV_SEM_IMAGEM; assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: indisponível nesta cópia (a imagem não pode ser lida)"));
  e.estado = IATV_FECHOU; assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: desligada neste filme"));
  e.estado = IATV_BAIXA_FALHOU; assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: a baixa falhou, nova tentativa no próximo filme"));
  e.estado = IATV_NAO_RODA; assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: não roda nesta TV"));
  e.estado = IATV_DESLIGADA; assert(iatv_linha_fmt(&e, &num) == NULL);
}

// Only scenes seen on 2+ pictures are shared, and only when they changed
static void dicas_mudaram(void) {
  IaTvEstado e;
  assert(iatv_ler("{\"e\":3,\"c\":[],\"s\":[{\"a\":1000,\"b\":5000,\"k\":\"nudity\",\"m\":0.9,\"f\":2},{\"a\":9000,\"b\":9500,\"k\":\"sex\",\"m\":0.7,\"f\":1}]}", &e) == 0);
  CleanIaDica d[8]; unsigned h1 = 0;
  int n = iatv_dicas(&e, d, 8, &h1);
  assert(n == 1 && d[0].ini == 1000 && d[0].fotos == 2 && !strcmp(d[0].tipo, "nudity") && h1 != 0);
  unsigned h2 = 0; iatv_dicas(&e, d, 8, &h2); assert(h1 == h2);
  assert(iatv_ler("{\"e\":3,\"c\":[],\"s\":[{\"a\":1000,\"b\":6000,\"k\":\"nudity\",\"m\":0.9,\"f\":3}]}", &e) == 0);
  iatv_dicas(&e, d, 8, &h2); assert(h1 != h2);
}

// With the AI on, the player's disk cache is on for films (at least 512 MB); never for live channels
static void cache_com_ia(void) {
  assert(iatv_cache_mb(0, 1, 0) == 512);
  assert(iatv_cache_mb(1024, 1, 0) == 1024);
  assert(iatv_cache_mb(256, 0, 0) == 256);
  assert(iatv_cache_mb(512, 1, 1) == 0);
}

// Reading ahead: state 9 with the seconds ahead
static void lendo_a_frente(void) {
  IaTvEstado e; int num = 0;
  assert(iatv_ler("{\"e\":9,\"p\":-1,\"c\":[],\"s\":[],\"f\":45,\"r\":\"\"}", &e) == 0);
  assert(e.estado == IATV_ADIANTE && e.adiante_s == 45);
  assert(!strcmp(iatv_linha_fmt(&e, &num), "IA: lendo à frente · %d s à frente") && num == 45);
}

// The editor's card: before, during, during with no known end, after; and scenes seen twice joined on the bar
static void tempos_do_cartao(void) {
  int seg; float f;
  assert(iatv_quando(95000, 100000, 110000, 0, &seg, &f) == IATV_ANTES && seg == 5 && f == 0.0f);
  assert(iatv_quando(95500, 100000, 110000, 0, &seg, &f) == IATV_ANTES && seg == 5);
  assert(iatv_quando(100000, 100000, 110000, 0, &seg, &f) == IATV_AGORA && seg == 10 && f == 0.0f);
  assert(iatv_quando(106000, 100000, 110000, 0, &seg, &f) == IATV_AGORA && seg == 4 && f > 0.59f && f < 0.61f);
  assert(iatv_quando(106000, 100000, 121000, 1, &seg, &f) == IATV_AGORA_ABERTA && f == 0.0f);
  assert(iatv_quando(110000, 100000, 110000, 0, &seg, &f) == IATV_DEPOIS && seg == 0 && f == 1.0f);
  assert(iatv_quando(113400, 100000, 110000, 0, &seg, &f) == IATV_DEPOIS && seg == 3);
  long t[5][2] = { { 50, 60 }, { 10, 20 }, { 15, 30 }, { 16, 18 }, { 60, 70 } };
  assert(iatv_juntar(t, 5) == 2 && t[0][0] == 10 && t[0][1] == 30 && t[1][0] == 50 && t[1][1] == 70);
  assert(iatv_juntar(t, 0) == 0);
  static IaTvEstado o; CleanItem ci[2];
  assert(iatv_ler("{\"e\":3,\"c\":[{\"a\":1,\"b\":9,\"k\":\"sex\",\"o\":1},{\"a\":20,\"b\":29,\"k\":\"sex\"}],\"s\":[]}", &o) == 0);
  assert(iatv_itens(&o, ci, 2) == 2 && ci[0].aberto == 1 && ci[1].aberto == 0);
}

int main(void) {
  tempos_do_cartao(); le_o_estado(); vira_itens(); linha_do_player(); dicas_mudaram(); cache_com_ia(); lendo_a_frente();
  printf("ok: iatv (7 tests)\n");
  return 0;
}
