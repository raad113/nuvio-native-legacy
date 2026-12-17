// NUVIO CLEAN LEGACY: A LISTA DE PULOS DO SERVIDOR DO NUVIO CLEAN (stage 1).
//
// No inicio de cada titulo o player chama cleanstream_pedir; um fio pede
// GET <servidor>/api/skips/<id>?pending=1&config=<niveis> (o mesmo pedido do Nuvio Clean),
// guarda a resposta nesta TV (ultimas 300, por titulo e niveis) e a publica. 404 = sem cenas.
// Falha: a lista guardada (CLEAN_SALVO); sem nenhuma, CLEAN_FALHOU e nova tentativa a cada
// minuto por 9 minutos. O endereco do servidor vem do build (NV_CLEANSTREAM_URL, nunca no
// codigo deste fork publico); sem ele, CLEAN_SEM_SERVIDOR. Testes: tests/cleanstream.sh.
#ifndef NV_CLEANSTREAM_H
#define NV_CLEANSTREAM_H
#include <stddef.h>
#include "cleanregras.h"
#include "cleanalinhar.h"

enum { CLEAN_NADA, CLEAN_CARREGANDO, CLEAN_OK, CLEAN_SALVO, CLEAN_FALHOU, CLEAN_SEM_SERVIDOR };

// 0 quando o id nao e tt<numeros> ou a base esta vazia. t/e = 0: filme.
int  cleanstream_montar_url(char *url, size_t n, const char *base, const char *imdb, int t, int e);
void cleanstream_pedir(const char *imdb, int t, int e);
void cleanstream_desligar(void);
// Copia a lista atual; *estado recebe um CLEAN_*. Devolve quantos itens.
int  cleanstream_itens(CleanItem *out, int max, int *estado);
// O ajuste "Nuvio Clean" (toda a TV, padrao ligado).
int  cleanstream_ligado(void);
void cleanstream_definir_ligado(int ligado);
// 1 quando este build tem o endereco do servidor.
int  cleanstream_tem_servidor(void);
// Testes: quem faz o GET (status HTTP; corpo malloc em 2xx), a base e o intervalo das novas tentativas.
void cleanstream_definir_buscador(int (*f)(const char *url, char **corpo, int *status));
void cleanstream_definir_base(const char *base);
void cleanstream_definir_intervalo_ms(unsigned ms);

// --- Stage 2a: por os itens nesta copia (cleanalinhar.c) ---
// Depois de cleanstream_pedir (um titulo novo limpa tudo isto). Cada mudanca abaixo refaz o
// posicionamento num fio; cleanstream_itens passa a dar os tempos desta copia.
// 1 quando a lista tem item com impressao digital ou correcoes: vale ler as falas desta copia.
int  cleanstream_quer_local(void);
// As falas desta copia (copiadas); `fonte` "embedded" ou "subtitle". Menos de 50 = nenhuma.
void cleanstream_local(const CleanFala *v, int n, const char *fonte);
// A chave desta copia (um hash; nunca o link) para o deslocamento aprendido.
void cleanstream_copia(const char *chave);
// Outra fonte do mesmo titulo: esquece as falas, a duracao e o resultado da copia anterior
// (volta aos tempos do servidor) e passa a usar `chave`.
void cleanstream_nova_copia(const char *chave);
// A duracao desta copia, quando conhecida.
void cleanstream_duracao(long dur_ms);
// Quantos posicionamentos ja foram publicados para este titulo (0 = os tempos do servidor);
// *movido_ms = maior mudanca do ultimo.
int  cleanstream_alinhado(int *movido_ms);
// As linhas de registro do ultimo posicionamento (sem links nem endereco).
int  cleanstream_relato(char *dst, size_t n);

#endif
