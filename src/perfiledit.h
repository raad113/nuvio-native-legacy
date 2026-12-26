// NUVIO CLEAN LEGACY: adding, editing and deleting a profile of the Nuvio account (the owner, December 2026:
// "User can't add or delete a profile"). Pure rules, no network and no SDL (tests/perfiledit.sh).
//
// The account has no "add one profile" call: sync_push_profiles takes THE WHOLE LIST, and a profile left out is
// removed. So the list is always built from the answer the account has just given, never from what this TV
// remembers, and every field this app doesn't edit goes back exactly as it came.
#ifndef NV_PERFILEDIT_H
#define NV_PERFILEDIT_H

#define PERFILEDIT_MAX 6   // the same limit as the Nuvio Clean app

enum { PERFILEDIT_CRIAR = 1, PERFILEDIT_EDITAR, PERFILEDIT_APAGAR };

typedef struct {
  int  indice;             // profile_index
  char nome[64];
  char cor[10];            // "#1E88E5"
  int  addonsDoPrincipal;  // only when creating
} PerfilEd;

// How many profiles the account's answer has; 0 = nothing usable (an error, never "no profiles").
int perfiledit_conta(const char *resposta);
int perfiledit_tem(const char *resposta, int indice);
// First free number for a new profile (2..6), or 0 when full or the answer isn't usable.
int perfiledit_livre(const char *resposta);
// The body of sync_push_profiles after the change (free it), or NULL when the change can't be made: an unusable
// answer, the main profile being deleted, a number taken or missing, an empty name.
char *perfiledit_corpo(const char *resposta, int acao, const PerfilEd *p, const char *cliente);
// 1 when `resposta` (asked again after the push) shows the change.
int perfiledit_confere(const char *resposta, int acao, const PerfilEd *p);
// 1 when a file name belongs to profile `indice`: "...-p<indice>" followed by something that isn't a digit.
int perfiledit_arquivo_de(const char *nome, int indice);
#endif
