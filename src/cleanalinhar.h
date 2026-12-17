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
// So pelas duracoes: uma troca de quadros (23,976/25 etc., a 0,3 %). 0 = iguais ou outra razao.
int clean_transf_quadros(long dur_local_ms, long dur_marcada_ms, CleanTransf *out);

#endif
