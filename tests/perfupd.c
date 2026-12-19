// bash tests/perfupd.sh
#include "perfupd.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  PerfParte p = { 0 };
  perfupd_somar(&p, "a", 3.0); perfupd_somar(&p, "home", 120.0); perfupd_somar(&p, "b", 50.0);
  assert(!strcmp(p.nome, "home") && p.ms == 120.0);
  perfupd_somar(NULL, "x", 1.0); perfupd_somar(&p, NULL, 999.0);
  assert(!strcmp(p.nome, "home"));
  printf("ok: perfupd (1 test)\n");
  return 0;
}
