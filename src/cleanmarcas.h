// NUVIO CLEAN LEGACY: marks that couldn't be sent. They used to be lost with "Could not share the scene"
// (the owner, 25 December 2026). Now they wait on the TV and go by themselves.
#ifndef NV_CLEANMARCAS_H
#define NV_CLEANMARCAS_H
#define CLEANMARCAS_MAX 20
#define CLEANMARCAS_TENTATIVAS 40   // then it's dropped: something is wrong with it
// `caminho` = "/api/contribute/..." (never the server's address). 1 = kept.
int  cleanmarcas_guardar(const char *caminho, const char *corpo);
int  cleanmarcas_n(void);
// Sends the waiting ones, oldest first; stops at the first that still can't go. Blocking. Returns how many left the list.
int  cleanmarcas_enviar(const char *base, int (*enviar)(const char *url, const char *corpo, char **resposta));
void cleanmarcas_passo(void);       // main loop: every 5 minutes while something waits
#endif
