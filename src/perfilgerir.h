// NUVIO CLEAN LEGACY: add, edit and delete a profile, make it a kids' profile, and its PIN, from the "Who's
// watching?" screen (the owner's mock-up, December 2026). perfilsel.c owns the screen and the PIN wheel; this
// file has the menu (hold OK), the form, the "Are you sure?" and the work with the account.
// The rules of the list sent to the account are in perfiledit.c (tested).
#ifndef NV_PERFILGERIR_H
#define NV_PERFILGERIR_H
#include <SDL2/SDL.h>
void perfilgerir_iniciar(void);
int  perfilgerir_pode_criar(void);        // the list is known and there is room
void perfilgerir_novo(void);              // the "+" circle
void perfilgerir_menu(int indice);        // OK held on a profile; ignores that OK until it's let go
int  perfilgerir_aberto(void);            // a panel, the keyboard or work under way: it owns the keys
int  perfilgerir_usado(void);             // something was opened: the screen doesn't close by itself any more
void perfilgerir_evento(const SDL_Event *e);
void perfilgerir_atualizar(float dt, Uint32 agora);
void perfilgerir_desenhar(Uint32 agora);
// The short line at the bottom ("Profile added"), or NULL.
const char *perfilgerir_aviso(Uint32 agora);

// What it needs from the screen, read once.
int  perfilgerir_pediu_abrir(void);       // profile_index to open, or 0
int  perfilgerir_pediu_foco(void);        // profile_index to put the focus on, or 0
// The wheel: PERIN_ADMIN = the main profile's PIN, PERIN_ATUAL = this profile's own PIN, PERIN_NOVO = choose a
// new one (typed twice, with the wheel explained).
enum { PERIN_NADA = 0, PERIN_ADMIN, PERIN_ATUAL, PERIN_NOVO };
int  perfilgerir_pediu_pin(int *indice);
void perfilgerir_pin_resposta(int ok, const char *pin);
#endif
