// NUVIO CLEAN LEGACY: teaching the AI (the owner, 25 December 2026: "it is too sensitive"). On TVs with an editor
// key, answers about scenes go to the skip server with the numbers the AI made of the pictures (never a
// picture, never the link); it trains a better "head" at night, and every TV asks for the newest one.
#ifndef NV_IAAULA_H
#define NV_IAAULA_H
#include <stddef.h>
#include "cleanregras.h"

// Pure (tests/iaaula.sh). The kind a scene of the list teaches ("kissing", "nudity", "sex"), or NULL.
const char *iaaula_rotulo(const char *categoria, const char *severidade);
// The list's scenes as "kind,start,end;..." ("-" = known, but not an example: unconfirmed, disputed, another
// kind, or not placed on this copy yet). Whole entries only.
void iaaula_sabidas(const CleanItem *v, int n, int colocadas, char *dst, size_t tam);
// {"copy":{"name":...,"size":0}, + the {"bags":...} of the Kotlin side. malloc, or NULL.
char *iaaula_corpo(const char *aulas, const char *arquivo);
// "https://.../api/teach/tt1%3A2%3A3"; 0 when it doesn't fit or the id isn't valid.
int iaaula_url(char *dst, size_t tam, const char *base, const char *imdb, int t, int e);

// The film the AI is on now (before its answers).
void iaaula_filme(const char *imdb, int t, int e, const char *arquivo);
// An editor's answer: `rotulo` "safe", "kissing", "nudity" or "sex"; `fonte` "mark", "right" or "not_a_scene".
void iaaula_ensinar(const char *rotulo, const char *fonte, long ini_ms, long fim_ms);
// Every second while the AI is on: sends the answers that are ready (every 10 s, on a thread).
void iaaula_passo(const CleanItem *v, int n, int colocadas);
// Before the AI is turned off or goes to another film: what is still waiting.
void iaaula_fim(const CleanItem *v, int n, int colocadas);
// When the AI starts: asks the server for the newest head, at most every 6 hours (on a thread).
void iaaula_cabeca(void);

// Platform (Android: NvPlayer through JNI; the rest: nothing). The first returns malloc or NULL.
char *iatv_aulas(int editor, const char *sabidas, int fim);
void  iatv_ensinar(const char *rotulo, const char *fonte, long ini_ms, long fim_ms);
int   iatv_cabeca_versao(void);
int   iatv_cabeca_guardar(const char *resposta, size_t n);
#endif
