// Nuvio Clean Legacy: the list sent to the account when a profile is added, edited or deleted.
#include "../src/perfiledit.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *CONTA =
  "[{\"id\":\"x\",\"profile_index\":1,\"name\":\"Ra\\\"ad \\u0631\",\"avatar_color_hex\":\"#1E88E5\",\"uses_primary_addons\":false,"
  "\"uses_primary_plugins\":false,\"avatar_id\":\"avatar_lalo\",\"avatar_url\":null,\"profile_background_id\":\"bg1\","
  "\"profile_background_url\":\"https://h/a.png?x=1,2\",\"is_primary\":true},"
  "{\"profile_index\":3,\"name\":\"Three\",\"avatar_color_hex\":\"#E53935\",\"uses_primary_addons\":true,"
  "\"uses_primary_plugins\":false,\"avatar_id\":null,\"avatar_url\":\"https://h/b.jpg\"}]";

static int conta(const char *s, const char *q) { int n = 0; while ((s = strstr(s, q))) { n++; s++; } return n; }

int main(void) {
  PerfilEd e = { 2, "Kids", "#E8963A", 1 };
  char *b;
  assert(perfiledit_conta(CONTA) == 2 && perfiledit_livre(CONTA) == 2);
  // Creating: the others go back untouched
  b = perfiledit_corpo(CONTA, PERFILEDIT_CRIAR, &e, "tv-1");
  assert(b);
  assert(conta(b, "\"profile_index\"") == 3);
  assert(strstr(b, "\"name\":\"Ra\\\"ad \\u0631\""));
  assert(strstr(b, "\"avatar_id\":\"avatar_lalo\"") && strstr(b, "\"profile_background_url\":\"https://h/a.png?x=1,2\""));
  assert(strstr(b, "\"avatar_url\":\"https://h/b.jpg\""));
  assert(strstr(b, "\"name\":\"Kids\",\"avatar_color_hex\":\"#E8963A\",\"uses_primary_addons\":true"));
  assert(strstr(b, "\"p_client_max_profiles\":6") && strstr(b, "\"p_origin_client_id\":\"tv-1\""));
  assert(!strstr(b, "\"id\":\"x\""));
  free(b);
  e.indice = 3; assert(!perfiledit_corpo(CONTA, PERFILEDIT_CRIAR, &e, "")); // taken
  e.indice = 1; assert(!perfiledit_corpo(CONTA, PERFILEDIT_CRIAR, &e, ""));
  // Editing: only the name and the colour
  e.indice = 3; snprintf(e.nome, sizeof e.nome, "A \"b\"");
  b = perfiledit_corpo(CONTA, PERFILEDIT_EDITAR, &e, "");
  assert(b && conta(b, "\"profile_index\"") == 2 && strstr(b, "\"name\":\"A \\\"b\\\"\"") && !strstr(b, "Three"));
  assert(strstr(b, "\"avatar_url\":\"https://h/b.jpg\"") && !strstr(b, "p_origin_client_id"));
  free(b);
  snprintf(e.nome, sizeof e.nome, "   "); assert(!perfiledit_corpo(CONTA, PERFILEDIT_EDITAR, &e, ""));
  // Deleting
  b = perfiledit_corpo(CONTA, PERFILEDIT_APAGAR, &e, "");
  assert(b && conta(b, "\"profile_index\"") == 1 && !strstr(b, "Three")); free(b);
  e.indice = 1; assert(!perfiledit_corpo(CONTA, PERFILEDIT_APAGAR, &e, ""));
  e.indice = 5; assert(!perfiledit_corpo(CONTA, PERFILEDIT_APAGAR, &e, ""));
  // An empty or broken answer never becomes a list
  e.indice = 2; snprintf(e.nome, sizeof e.nome, "K");
  assert(!perfiledit_corpo("[]", PERFILEDIT_CRIAR, &e, "") && !perfiledit_corpo(NULL, PERFILEDIT_CRIAR, &e, ""));
  assert(!perfiledit_corpo("{\"message\":\"x\"}", PERFILEDIT_CRIAR, &e, "") && !perfiledit_livre("[]"));
  assert(!perfiledit_corpo("[{\"profile_index\":1,\"name\":\"a\"},{\"name\":\"b\"}]", PERFILEDIT_CRIAR, &e, ""));
  // Full
  assert(!perfiledit_livre("[{\"profile_index\":1},{\"profile_index\":2},{\"profile_index\":3},{\"profile_index\":4},{\"profile_index\":5},{\"profile_index\":6}]"));
  // Checking the answer afterwards
  e.indice = 3; snprintf(e.nome, sizeof e.nome, "Three");
  assert(perfiledit_confere(CONTA, PERFILEDIT_CRIAR, &e) && !perfiledit_confere(CONTA, PERFILEDIT_APAGAR, &e));
  assert(!perfiledit_confere("[]", PERFILEDIT_APAGAR, &e));
  e.indice = 2; assert(!perfiledit_confere(CONTA, PERFILEDIT_CRIAR, &e) && perfiledit_confere(CONTA, PERFILEDIT_APAGAR, &e));
  // Whose file is it
  assert(perfiledit_arquivo_de("ajustes-p2.txt", 2) && perfiledit_arquivo_de("selos-p2-1.json", 2));
  assert(perfiledit_arquivo_de("catalogo-00ff-p2.bin.tmp", 2) && perfiledit_arquivo_de("x-p20-p2", 2));
  assert(!perfiledit_arquivo_de("ajustes-p22.txt", 2) && !perfiledit_arquivo_de("ajustes-p1.txt", 2) && !perfiledit_arquivo_de("perfil.txt", 2));
  puts("perfiledit: ok");
  return 0;
}
