// Nuvio Clean Legacy: the next episode of a finished one is remembered between starts (cwordem.h, CwoProx).
#include "cwordem.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  char txt[CWO_FILEIRA_MAX * 260 + 1], de_novo[sizeof txt], id[32];
  CwoProx p;
  int i;
  assert(!cwo_prox("tt1:2:6", &p));
  assert(cwo_prox_lembrar("tt1:2:6", 2, 7, "After\tthe\nCeremony", 1234567890123LL));
  assert(!cwo_prox_lembrar("tt1:2:6", 2, 7, "After\tthe\nCeremony", 1234567890123LL));   // same: nothing to write
  assert(cwo_prox_lembrar("tt2:1:10", 2, 1, "", CWO_SEM_DATA));
  assert(cwo_prox_texto(txt, sizeof txt) > 0);
  cwo_prox_ler("");
  assert(!cwo_prox("tt1:2:6", &p));
  cwo_prox_ler(txt);
  assert(cwo_prox("tt1:2:6", &p) && p.temporada == 2 && p.episodio == 7 && p.estreiaMs == 1234567890123LL);
  assert(!strcmp(p.nome, "After the Ceremony"));
  assert(cwo_prox("tt2:1:10", &p) && p.temporada == 2 && p.episodio == 1 && !p.nome[0] && p.estreiaMs == CWO_SEM_DATA);
  assert(!cwo_prox("tt1:2:7", &p));
  cwo_prox_texto(de_novo, sizeof de_novo);
  assert(!strcmp(txt, de_novo));
  assert(cwo_prox_lembrar("tt1:2:6", 2, 8, "x", CWO_SEM_DATA) && cwo_prox("tt1:2:6", &p) && p.episodio == 8);
  cwo_prox_ler("broken\nttx\t1\n\ntt3:1:1\t1\t2\t5\tok\n");
  assert(cwo_prox("tt3:1:1", &p) && p.episodio == 2 && !cwo_prox("broken", &p));
  for (i = 0; i < CWO_FILEIRA_MAX + 5; i++) { snprintf(id, sizeof id, "tt%d:1:1", 100 + i); assert(cwo_prox_lembrar(id, 1, 2, "n", 1)); }
  assert(!cwo_prox("tt3:1:1", &p) && !cwo_prox("tt104:1:1", &p) && cwo_prox("tt105:1:1", &p) && cwo_prox(id, &p));
  puts("cwproximo: OK");
  return 0;
}
