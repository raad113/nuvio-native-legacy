// NUVIO CLEAN LEGACY: A IA NA TV, LADO C (o dono, 18/12/2026; plano docs/superpowers/plans/2026-12-18-ai-on-the-tv.md).
//
// A IA roda no Kotlin (android/.../ai/IaTela.kt): copia a imagem do filme uma vez por segundo,
// avalia beijo/nudez/sexo e da o que cobrir. O C le o estado uma vez por segundo (um JSON),
// cobre com a cobertura C (CleanItem ia = 2: coberto em todo perfil, nunca pulado), escreve a
// linha de estado no player e partilha as cenas como dicas. Nenhuma imagem sai da TV.
// Fora do Android as funcoes de plataforma nao fazem nada. Testes: tests/iatv.sh.
#ifndef NV_IATV_H
#define NV_IATV_H
#include <stddef.h>
#include "cleanregras.h"
#include "cleanstream.h"

enum { IATV_DESLIGADA, IATV_BAIXANDO, IATV_COMECANDO, IATV_VENDO, IATV_TROPECOU,
       IATV_SEM_IMAGEM, IATV_FECHOU, IATV_BAIXA_FALHOU, IATV_NAO_RODA, IATV_ADIANTE };

#define IATV_COBRIR_MAX 64
#define IATV_CENAS_MAX 64

typedef struct { long ini_ms, fim_ms; char tipo[12]; float pico; int fotos, aberto; } IaTvCena;
typedef struct {
  int estado, progresso;
  int adiante_s;   // lendo a frente: quantos segundos a frente da tela
  int nc, ns;
  IaTvCena cobrir[IATV_COBRIR_MAX];
  IaTvCena cenas[IATV_CENAS_MAX];
  char relato[640];
} IaTvEstado;

// Le o JSON do Kotlin ({"e","p","c":[{"a","b","k","o":1 = fim nao conhecido}],"s":[{"a","b","k","m","f"}],"r"}). 0, ou -1 (estado zerado).
int  iatv_ler(const char *json, IaTvEstado *e);
// O que cobrir como itens da cobertura C (ia = 2). Quantos.
int  iatv_itens(const IaTvEstado *e, CleanItem *out, int max);
// O texto (portugues, para i18n) da linha do player e o numero dele; NULL com a IA desligada.
const char *iatv_linha_fmt(const IaTvEstado *e, int *num);
// As cenas para partilhar (so as vistas em 2 imagens ou mais) e um resumo delas (*marca muda
// quando elas mudam).
int  iatv_dicas(const IaTvEstado *e, CleanIaDica *out, int max, unsigned *marca);

// Onde o filme esta numa cena (o cartao do editor): antes, durante, durante sem fim conhecido, ou
// depois. *seg = segundos que faltam (ou que passaram); *frac = quanto da cena ja tocou, 0 a 1.
enum { IATV_ANTES, IATV_AGORA, IATV_AGORA_ABERTA, IATV_DEPOIS };
int  iatv_quando(long pos_ms, long ini_ms, long fim_ms, int aberto, int *seg, float *frac);
// Ordena os trechos {ini, fim} e junta os que se tocam (a mesma cena vista por duas TVs). Quantos ficam.
int  iatv_juntar(long (*t)[2], int n);

// O cache em disco do player para este video: com a IA ligada, pelo menos 512 MB (a leitura a frente
// le dele); canal ao vivo nunca. O ajuste do espectador nao muda.
int  iatv_cache_mb(int ajuste_mb, int ia_ligada, int canal);

// Plataforma (Android: NvPlayer por JNI; o resto: nada).
void iatv_ligar(int ligar, const char *chave);
int  iatv_estado_cru(char *dst, size_t n);   // bytes do JSON, 0 quando nao ha
void iatv_nao_cena(long ini_ms);
// O app verdadeiro (ProvaAparelho.kt): pede o passe em segundo plano (endereco do servidor do
// build) e le o passe, o id desta instalacao e o estado ("proven" / "not proven: ..."). 1 com id.
void iatv_prova_iniciar(const char *base);
int  iatv_prova(char *passe, size_t np, char *aparelho, size_t na, char *estado, size_t ne);
#endif
