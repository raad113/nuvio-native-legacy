// NUVIO CLEAN LEGACY: UMA LISTA DE PASTA COMO FILEIRA NA HOME (dono, 18/12/2026: "Top 25 Shows do
// Discover numa fileira separada"). Segurar OK num cartao de pasta -> "Mostrar como fileira na
// Home": cada lista da pasta vira uma fileira de titulos (uma por lista), como copia — a pasta
// continua no Discover. Por perfil (colfixas-p<N>.txt). As fileiras entram na descoberta como
// catalogos de base "nvcolfix:" (descoberta.c), entao o editor de fileiras as move e esconde
// como as outras. Testado em tests/colfixas.sh (o nucleo de texto).
#ifndef NV_COLFIXAS_H
#define NV_COLFIXAS_H
#include <stddef.h>

#define COLFIXA_MAX 48
#define COLFIXA_BASE "nvcolfix:"
typedef struct { char pasta[96]; int fonte; char tipo[8]; char titulo[96]; } ColFixa;

// Nucleo puro: o arquivo "pasta\tfonte\ttipo\ttitulo" por linha (# = comentario).
int  colfixa_ler_texto(const char *txt, ColFixa *v, int max);
int  colfixa_texto(const ColFixa *v, int n, char *dst, size_t cap);   // bytes, -1 sem espaco
// O id de catalogo de uma fixa ("<pasta>~<fonte>") e a chave da fileira ("nvcolfix_<tipo>_<id>").
void colfixa_id(const ColFixa *f, char *dst, size_t n);
void colfixa_chave(const ColFixa *f, char *dst, size_t n);
// Le "<pasta>~<fonte>"; 1 = ok.
int  colfixa_id_ler(const char *id, char *pasta, size_t n, int *fonte);

#ifndef NV_COLFIXAS_PURO
#include "colecoes.h"
// As fixas do perfil ativo (relidas na troca de perfil).
int  colfixa_n(void);
int  colfixa_item(int i, ColFixa *out);
int  colfixa_tem(const char *pasta);
// Liga (todas as listas da pasta) ou desliga. 1 = ficou na Home, 0 = saiu, -1 = nada a fazer.
int  colfixa_alternar(const ColFolder *f);
// Fio principal, a cada mudanca das colecoes: copia a fonte de cada fixa (a montagem da Home roda
// em outro fio e nao pode ler colecoes.c enquanto a conta o reconstroi).
void colfixa_sincronizar(void);
// A copia da fonte da fixa de id "<pasta>~<fonte>"; 1 = existe.
int  colfixa_fonte(const char *id, ColSource *out);
#endif
#endif
