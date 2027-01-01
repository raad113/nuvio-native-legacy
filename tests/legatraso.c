#include "legatraso.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  int a = legatraso_dono("tt5834204", 2, 12), b = legatraso_dono("tt5834204", 2, 13), f = legatraso_dono("tt0332452", 0, 0);
  assert(a > 0 && b > 0 && f > 0 && a != b && a != f);
  assert(a == legatraso_dono("tt5834204:2:12", 2, 12));
  assert(legatraso_ao_abrir(3400, a, a) == 3400);      // the same episode again
  assert(legatraso_ao_abrir(3400, a, b) == 0);         // the next one
  assert(legatraso_ao_abrir(-3400, a, f) == 0);
  assert(legatraso_ao_abrir(3400, 0, a) == 0);         // saved by an older version
  assert(legatraso_ao_abrir(300, a, b) == 300);        // fine adjustment of this TV
  assert(legatraso_ao_abrir(3400, LEGATRASO_AJUSTES, b) == 3400);
  assert(legatraso_ao_sincronizar(3400, a) == 0);
  assert(legatraso_ao_sincronizar(-400, a) == -400);
  assert(legatraso_ao_sincronizar(3400, LEGATRASO_AJUSTES) == 3400);
  puts("legatraso: ok");
  return 0;
}
