// NUVIO CLEAN LEGACY: A ABERTURA DO NUVIO CLEAN (escolha do dono, dezembro de 2026: "como a
// Netflix e o Prime Video", com o nosso logo, cores e som). Porte de
// CleanStreamOpeningIntro.kt: 3,45 s por cima de tudo, a Home montando por baixo. O palco
// azul-noite com o brilho teal, o contorno do play se desenha em luz e enche, "nuvio" e
// "clean" sobem, um reflexo passa, "Feito com ♥ por Raad" aparece, e tudo se aproxima e some.
// Toca a cada vez que o app aparece na tela (main.c), menos ao voltar de algo que o proprio
// app abriu (Android: NuvioActivity.aberturaPermitida). Qualquer botao pula.
// Regras e tempo: cleanaberturaregras.c (testado).
#ifndef NV_CLEANABERTURA_H
#define NV_CLEANABERTURA_H
#include <SDL2/SDL.h>

void cleanabertura_iniciar(const char *dirArte);   // depois de gfx_iniciar
void cleanabertura_comecar(void);                  // toca agora (com o som escolhido)
int  cleanabertura_desenhar(Uint32 agora);         // por cima do quadro; 0 quando acabou
int  cleanabertura_ativa(void);
void cleanabertura_pular(void);
// 1 quando a abertura pode tocar ao voltar a tela (Android: nao depois de algo que o app abriu).
int  cleanabertura_pode_voltar(void);

#endif
