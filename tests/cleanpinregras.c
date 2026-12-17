// Nuvio Clean Legacy: the PIN wheel's keys and the film-strip poster list (src/cleanpinregras.c).
//   bash tests/cleanpinregras.sh
#include "../src/cleanpinregras.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void roda(void) {
  CpDial d; cp_iniciar(&d);
  assert(d.linha == 0 && d.n == 0);
  assert(cp_tecla(&d, CP_CIMA) == CP_NADA && d.linha == 0);         // stops at 1 2 3
  assert(cp_tecla(&d, CP_BAIXO) == CP_LINHA && d.linha == 1);
  assert(cp_tecla(&d, CP_ESQ) == CP_DIGITO && d.pin[0] == '4');
  assert(d.linha == 1);                                                // the wheel stays on its row
  assert(cp_tecla(&d, CP_OK) == CP_DIGITO && d.pin[1] == '5');
  assert(cp_tecla(&d, CP_VOLTAR) == CP_APAGOU && d.n == 1);
  assert(cp_tecla(&d, CP_DIR) == CP_DIGITO && d.pin[1] == '6');
  cp_tecla(&d, CP_BAIXO);
  assert(d.linha == 2);
  assert(cp_tecla(&d, CP_BAIXO) == CP_DIGITO && d.pin[2] == '0');     // below 7 8 9: zero
  assert(cp_tecla(&d, '7') == CP_COMPLETO && !strcmp(d.pin, "4607"));
  assert(cp_tecla(&d, CP_OK) == CP_NADA && d.n == 4);                 // nothing more until cleared
  cp_limpar(&d);
  assert(d.n == 0 && d.pin[0] == 0 && d.linha == 2);
  assert(cp_tecla(&d, CP_VOLTAR) == CP_FECHAR);
}

static void rapido(void) {        // four quick presses all count, checked once
  CpDial d; cp_iniciar(&d);
  int completos = 0;
  for (int i = 0; i < 6; i++) if (cp_tecla(&d, CP_OK) == CP_COMPLETO) completos++;
  assert(completos == 1 && !strcmp(d.pin, "2222"));
}

static void catalogo(void) {
  char ids[8][16];
  const char *j = "{\"metas\":[{\"id\":\"tt0111161\",\"type\":\"movie\"},{\"id\":\"kitsu:1\"},{\"id\":\"tt0068646\"}]}";
  assert(cp_ids_catalogo(j, ids, 8) == 2 && !strcmp(ids[0], "tt0111161") && !strcmp(ids[1], "tt0068646"));
  assert(cp_ids_catalogo("nope", ids, 8) == 0);
}

static void mistura(void) {
  char a[2][16] = { "tt1", "tt2" }, b[1][16] = { "tt3" }, c[2][16] = { "tt1", "tt4" }, fora[1][16] = { "tt4" }, out[8][16];
  int n = cp_misturar(a, 2, b, 1, c, 2, (const char (*)[16])fora, 1, out, 8);
  assert(n == 3 && !strcmp(out[0], "tt1") && !strcmp(out[1], "tt3") && !strcmp(out[2], "tt2"));
}

int main(void) {
  roda(); rapido(); catalogo(); mistura();
  printf("ok: cleanpinregras (4 tests)\n");
  return 0;
}
