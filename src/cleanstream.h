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
#include "cleanpalavras.h"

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

// --- Stage 2b: dialogo e palavroes (cleanancoras.c, cleanpalavras.c) ---
// As "anchors" da lista (palavroes perto de cada cena) e uma legenda INGLESA baixada em segundo
// plano poem as cenas sem impressao digital nesta copia ("by dialogue") e dao os palavroes a
// silenciar nos tempos desta copia. Precisa das falas desta copia (cleanstream_local).
// Pede a legenda inglesa do OpenSubtitles (addon do Stremio): a lista, a primeira em ingles,
// ate 3 MB. `extras` = "filename=...&videoSize=..." ou "" (nunca o link do video).
void cleanstream_ingles_pedir(const char *imdb, int t, int e, const char *extras);
// Uma legenda inglesa que o player ja conhece (endereco): vale mais que a do OpenSubtitles.
void cleanstream_ingles_url(const char *url);
// Liga/desliga o silenciar pelas legendas (o ajuste); ligado, as falas desta copia interessam.
void cleanstream_mudos_ligado(int ligado);
// Os trechos a silenciar da legenda inglesa, ja nos tempos desta copia (ordenados).
int  cleanstream_mudos_legenda(CleanMudo *out, int max);
// --- Cenas da IA de outras TVs (aiScenes) ---
// Vem com a lista; entram em cleanstream_itens (depois dos itens da lista, ia = 1) so depois de
// uma rodada de posicionamento, nos tempos desta copia: pela impressao digital, senao por
// quadros, senao como estao quando as duracoes diferem ate 1,5 s; as outras ficam de fora.
// "Nao e cena": POST /api/ai-scenes/<id>/wrong com os tempos do SERVIDOR, uma vez por cena.
void cleanstream_ia_errada(const CleanItem *it);
// Testes: quem faz o POST (status HTTP; *resposta = corpo malloc, ou NULL).
void cleanstream_definir_envio(int (*f)(const char *url, const char *corpo, char **resposta));

// --- Marcar uma cena que faltou (como o Nuvio Clean) ---
// O corpo de POST /api/contribute: tempos desta copia, o tipo, e com 50 falas ou mais a impressao
// digital desta copia (kind "embedded" ou "subtitle"); `copia` = nome do arquivo ("" = nenhum).
// Bytes escritos, ou -1 quando nao cabe.
int  clean_marca_json(char *dst, size_t n, long ini_ms, long fim_ms, const char *categoria, const char *severidade,
                      const char *canal, const char *comentario, const CleanFala *falas, int nfalas,
                      const char *fonte, long dur_ms, const char *copia);
// Manda a marca do titulo atual num fio (com as falas desta copia que cleanstream_local guardou).
void cleanstream_marcar(long ini_ms, long fim_ms, const char *categoria, const char *severidade,
                        const char *canal, const char *comentario, const char *copia);
// Uma vez por resposta: 0 nada ainda, 1 enviada (espera confirmacao), 2 aprovada, -1 falhou (rede),
// 3 kept on the TV and sent by itself later (cleanmarcas.h),
// -2 o servidor recusou (4xx: longa demais, marcas demais).
// -3 the title has no IMDb number, so there is nothing to file the scene under.
int  cleanstream_marca_resultado(void);
// --- As cenas da IA desta TV, partilhadas como dicas (POST /api/hints/<id>, source "ai") ---
typedef struct { long ini, fim; char tipo[12]; float pico; int fotos; } CleanIaDica;
// O corpo do POST: so as cenas vistas em 2 imagens ou mais (as de uma imagem ficam nesta TV), com
// a impressao digital desta copia (50 falas ou mais). Bytes; 0 = nada a mandar; -1 = nao cabe.
int  clean_ia_dicas_json(char *dst, size_t n, const CleanIaDica *v, int nv, const CleanFala *falas, int nfalas,
                         const char *fonte, long dur_ms);
// Manda as dicas do titulo atual num fio (com as falas desta copia guardadas por cleanstream_local).
void cleanstream_ia_dicas(const CleanIaDica *v, int n);
// --- O app verdadeiro (ProvaAparelho.kt no Android) ---
// O passe e o id desta instalacao; vao como X-CleanStream-Token / X-CleanStream-Device SO nos
// pedidos ao servidor de pulos (nunca a outro site). "" = nenhum.
void cleanstream_definir_prova(const char *passe, const char *aparelho);
// As linhas de cabecalho para `url` (0, 1 ou 2; d1 = aparelho, d2 = passe). Valor com quebra de
// linha nao vale.
int  cleanstream_cabecalhos(const char *url, char *d1, size_t n1, char *d2, size_t n2);
// The editor key: sent as X-CleanStream-Editor only to the skip server (letters, digits, - and _
// only; anything else = no key). cleanstream_editor() = 1 when one is set. Never logged.
void cleanstream_definir_editor(const char *chave);
int  cleanstream_editor(void);
int  cleanstream_cabecalho_editor(const char *url, char *d, size_t n);
// O endereco do servidor (do build); "" sem servidor. Nunca para o registro.
const char *cleanstream_base(void);
// POST of JSON to the server with this TV's headers. The HTTP code, 0 = no answer. Blocking.
int cleanstream_enviar(const char *url, const char *corpo, char **resposta);
// Quem le os bytes de uma legenda: frases com texto (strdup cada). O app usa legenda.c.
void cleanstream_definir_leitor(int (*f)(const char *bytes, long n, CleanFrase **out));

#endif
