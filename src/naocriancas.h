// NUVIO CLEAN LEGACY: titles kids' profiles don't see in the rows and folders (the server's list, the same one
// Nuvio Clean uses: strong sexual films such as 365 Days, plus the editors' choices). The list is kept on the TV.
#ifndef NV_NAOCRIANCAS_H
#define NV_NAOCRIANCAS_H
// Reads the saved list and, now and then, asks for a new one on a thread of its own. Cheap: call it any time.
void naocriancas_passo(void);
// 1 when the profile in use is a kids' one and the title is on the list. `imdb` may carry ":season:episode".
int  naocriancas_oculta(const char *imdb);
// Pure, tested: the ids of {"ids":["tt1",...]}, sorted (free it). *n = -1 when the answer isn't a list.
long *naocriancas_ler(const char *json, int *n);
int  naocriancas_tem(const long *ids, int n, const char *imdb);
#endif
