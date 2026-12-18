// NUVIO CLEAN LEGACY: ALINHAR OS PULOS COM ESTA COPIA DO FILME (stage 2a).
//
// Copias diferentes de um filme (versao do diretor, streaming, Blu-ray, PAL) poem a mesma
// cena em tempos diferentes. As legendas das duas acompanham a mesma fala, entao o desenho
// dos tempos das falas e uma impressao digital de cada copia. Para cada cena, as falas ao
// redor dela na copia marcada sao comparadas com todas as falas desta copia, e vale o
// deslocamento (e a razao de quadros) em que a maioria se encaixa. Porte do
// CleanStreamAligner.kt do Nuvio Clean, com as mesmas constantes. Sem SDL: testado em
// tests/cleanalinhar.sh.
#ifndef NV_CLEANALINHAR_H
#define NV_CLEANALINHAR_H
#include "cleanregras.h"

typedef struct { long ini, fim; } CleanFala;                     // uma fala, ms
typedef struct { CleanFala *falas; int n; long dur_ms; } CleanRef; // falas por ini; dur 0 = ?
typedef struct { double escala; long desloc_ms; } CleanTransf;

#define CLEAN_REF_MIN_FALAS 50
#define CLEAN_REF_MAX_FALAS 6000

// round(ms * escala + desloc), nunca abaixo de 0
long clean_transf_aplicar(CleanTransf t, long ms);
// Onde uma cena em `t_ms` da copia `marcada` fica nesta (`local`). 1 = achou (*out), 0 = nao
// da para dizer com seguranca. A mesma copia (mesmas falas) = escala 1, desloc 0.
int clean_transf_em(const CleanRef *local, const CleanRef *marcada, long t_ms, CleanTransf *out);
// Um deslocamento para o filme inteiro (legendas cortadas de outro jeito); 1 = achou.
int clean_transf_filme(const CleanRef *local, const CleanRef *outra, CleanTransf *out);
// So pelas duracoes: uma troca de quadros (23,976/25 etc., a 0,3 %). 0 = iguais ou outra razao.
int clean_transf_quadros(long dur_local_ms, long dur_marcada_ms, CleanTransf *out);

// --- Onde cada item fica nesta copia (regras do stage 2a) ---
enum { CLEAN_COMO_NADA, CLEAN_COMO_DIGITAL, CLEAN_COMO_CORRECAO, CLEAN_COMO_QUADROS,
       CLEAN_COMO_EMPRESTADO, CLEAN_COMO_APRENDIDO, CLEAN_COMO_DIALOGO };
// Stage 2b: onde um tempo dos dados cai nesta copia pelo dialogo (cleanancoras + a legenda
// inglesa alinhada a esta copia); -1 = o dialogo nao diz.
typedef struct { long (*mapa)(void *u, long t_ms); void *u; } CleanDialogo;
typedef struct { char ref_id[17]; long desloc_ms; } CleanCorrecao;   // correcao compartilhada
typedef struct { const char *ref_id; const CleanRef *ref; } CleanRefDe; // ref NULL = nao baixada
// Emprestimo de um lado so: ate 10 min da cena alinhada mais perto (pelo inicio na copia marcada)
#define CLEAN_EMPRESTA_MAX_MS 600000L
#define CLEAN_SEM_MEDIANA (-2147483647L)

// Reescreve v[i].ini_ms/fim_ms com os tempos desta copia e diz como em como[i]. Com
// impressao digital: pelas falas, senao por quadros (ref->dur_ms ou v.dur_ms), senao igual.
// Sem: correcao compartilhada cuja copia se alinha com esta, quadros, depois o deslocamento
// aprendido (so quando nada se alinhou nesta vez), emprestimo (entre dois alinhados a qualquer
// distancia; de um lado so ate 10 min). Emprestam so os alinhados por falas ou correcao.
// Inicio >= 0, fim >= inicio + 500. Devolve quantos se alinharam (DIGITAL + CORRECAO); com
// algum, *mediana_ms = mediana do deslocamento dos itens sem impressao digital (sem nenhum
// desses: CLEAN_SEM_MEDIANA). Item sem durationMs usa a primeira duracao conhecida da lista.
int clean_posicionar(CleanItem *v, int n, unsigned char *como, const CleanRef *local, long dur_local_ms,
                     const CleanRefDe *refs, int nrefs, const CleanCorrecao *cor, int ncor,
                     int tem_aprendido, long aprendido_ms, long *mediana_ms);
// O mesmo com o passo do dialogo (stage 2b): itens sem impressao digital vao primeiro pelo
// dialogo (CLEAN_COMO_DIALOGO, conta como alinhado e empresta), depois correcao, quadros...
// `dlg` NULL = clean_posicionar.
int clean_posicionar_dlg(CleanItem *v, int n, unsigned char *como, const CleanRef *local, long dur_local_ms,
                         const CleanRefDe *refs, int nrefs, const CleanCorrecao *cor, int ncor,
                         int tem_aprendido, long aprendido_ms, const CleanDialogo *dlg, long *mediana_ms);

// `corrections` da resposta de /api/skips ([{refId, offsetMs}]): quantas (0 sem a lista).
int clean_correcoes(const char *json, CleanCorrecao *out, int max);
// Uma impressao digital de /api/refs ({cues:[[ini,fim],...], durationMs}): tira ini < 0,
// fim <= ini e repetidas, ordena, ate 6000. 1 = ok (liberar out->falas); 0 = menos de 50.
int clean_ref_extrair(const char *json, CleanRef *out);

#endif
