#ifndef NV_AMOSTRA_H
#define NV_AMOSTRA_H
// Nuvio Clean Legacy: WHAT WAS RUNNING IN A SLOW FRAME (Android). It only goes in the log, which leaves the
// TV when the viewer sends it. (3.1.6 needed a setting that was off, and the owner's log came without it.)
// A timer wakes only when a frame is past AMOSTRA_INI_MS: a normal frame costs one timer call. Every
// AMOSTRA_PASSO_MS it notes where the drawing thread is and which of our functions called it (return
// addresses found on its own stack). Only code addresses, relative to the library; read them with
// the build's symbols (tools/amostra.py).
#include <stddef.h>
#define AMOSTRA_INI_MS   12
#define AMOSTRA_PASSO_MS 2
void amostra_ligar(int sim);          // drawing thread only, any time
void amostra_quadro(void);            // start of a frame: arms, forgets the last one
void amostra_parar(void);             // before the swap: no more samples in this frame
void amostra_guardar(void);           // the last frame is the worst so far: keep its samples
int  amostra_texto(char *dst, size_t n);   // the kept samples in one line, then forgets them; 0 = none
#endif
