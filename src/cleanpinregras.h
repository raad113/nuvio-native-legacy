// NUVIO CLEAN LEGACY: A RODA DO PIN, REGRAS SEM DESENHO (o desenho do dono, look A; porte do
// PIN de ProfileSelectionScreen.kt do Nuvio Clean). Uma linha por vez: 1 2 3, 4 5 6, 7 8 9.
// Cima/baixo trocam a linha (param nas pontas); esquerda, OK e direita entram o numero da
// esquerda, do meio e da direita; baixo na linha 7 8 9 entra 0. A roda fica na linha.
// Voltar apaga um; sem nenhum, fecha. Tambem a lista de posteres das faixas de filme.
// Testado em tests/cleanpinregras.sh.
#ifndef NV_CLEANPINREGRAS_H
#define NV_CLEANPINREGRAS_H

#define CP_PIN_LEN 4
typedef struct { int linha; char pin[CP_PIN_LEN + 1]; int n; } CpDial;
enum { CP_NADA, CP_DIGITO, CP_LINHA, CP_APAGOU, CP_FECHAR, CP_COMPLETO };
// Teclas (alem de '0'..'9')
enum { CP_CIMA = 1000, CP_BAIXO, CP_ESQ, CP_OK, CP_DIR, CP_VOLTAR };

void cp_iniciar(CpDial *d);            // linha 1 2 3, nada digitado
int  cp_tecla(CpDial *d, int tecla);   // um CP_*; CP_COMPLETO no 4o numero
void cp_limpar(CpDial *d);             // PIN errado: apaga tudo, a linha fica

// Ids IMDb (tt + digitos) de metas[].id de um catalogo Stremio.
int cp_ids_catalogo(const char *json, char ids[][16], int max);
// Mistura alternando a, b, c, sem repetir e sem os de `fora`.
int cp_misturar(char a[][16], int na, char b[][16], int nb, char c[][16], int nc,
                const char (*fora)[16], int nfora, char out[][16], int max);

#endif
