#ifndef ARABE_H
#define ARABE_H
#include "catalogo.h"
// Nuvio Clean Legacy: films and shows made in Arabic are shown in Arabic, whatever the app's language (the
// owner, 22/12/2026): name, story, genres, episodes, and the name written in Arabic when TMDB has no Arabic
// logo. "Made in Arabic" is TMDB's original_language "ar". Setting "Arabic titles in Arabic", on by default.
// One small TMDB request per title, once: the answer is kept on the TV (arabe.txt), also "not Arabic".
int  arabe_aplicar(CatItem *c);                 // writes the Arabic texts on the item; 1 = something changed
void arabe_pedir_lote(const CatItem *v, int n); // asks in the background for titles not known yet
void arabe_resolver(const char *imdb, const char *tipo);  // waits for the answer (never on the drawing thread)
const char *arabe_lingua(const char *imdb, const char *tipo, const char *normal);  // "ar" or `normal`
int  arabe_logo(const CatItem *c);              // 0 not Arabic, 1 no Arabic logo (write the name), 2 the item has it
// A TMDB list entry [p,f) of a film/show made in Arabic: its original name replaces dst. 1 = replaced.
int  arabe_titulo_tmdb(const char *p, const char *f, char *dst, size_t n);
// Pure (tested)
int  arabe_tem_letra(const char *s);
int  arabe_ler_find(const char *json, int serie, long *idT, char *tit, size_t nt, char *sin, size_t ns);  // 1 Arabic, 0 no, -1 unknown to TMDB
#endif
