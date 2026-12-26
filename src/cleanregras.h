// NUVIO CLEAN LEGACY: AS REGRAS DE PULAR E SILENCIAR (Nuvio Clean: CleanStreamRules.kt).
//
// A lista vem do servidor do Nuvio Clean (GET /api/skips/<id>?pending=1, cleanstream.c):
// `skips` sao cenas confirmadas, `pending` as ainda nao confirmadas. Cada item tem
// startMs/endMs, channel ("audio" = palavra a silenciar; "both"/"video" = cena a pular),
// category, severity, disputed, forChildren (padrao true) e durationMs (duracao da copia
// em que foi marcado). Sem estado do player: tudo aqui e testado (tests/cleanregras.sh).
#ifndef NV_CLEANREGRAS_H
#define NV_CLEANREGRAS_H

typedef struct {
  long ini_ms, fim_ms;
  int audio;        // 1 = palavra a silenciar, 0 = cena a pular
  int confirmada;   // veio de `skips`
  int disputada;    // espectadores disseram "nao e cena"
  int criancas;     // forChildren: 0 = marca de um so espectador, perfis infantis esperam
  char categoria[16], severidade[8];
  long dur_ms;      // duracao da copia marcada (0 = desconhecida)
  char ref_id[17];  // impressao digital da copia marcada (16 hex; vazio = nenhuma)
  int ia;           // 1 = cena da IA de outras TVs (aiScenes), 2 = da IA desta TV pela tela; categoria = kissing/nudity/sex
  long srv_ini, srv_fim;   // os tempos do servidor (ficam depois do posicionamento)
  int aberto;       // IA desta TV: o fim ainda nao e conhecido (as fotos nao passaram dele)
} CleanItem;

// Editor mode: the category and severity a mark gets for an AI kind (kissing = sex/low,
// nudity = nudity/medium, sex = sex/high). 0 for any other kind.
int clean_ia_marca(const char *tipo, const char **categoria, const char **severidade);

// Margens do Nuvio Clean: ativa de inicio - 1 s ate fim + 1 s - 0,3 s; o pulo cai em fim + 1 s + 50 ms.
#define CLEAN_MARGEM_MS 1000L
#define CLEAN_MARGEM_FIM_MS 300L
#define CLEAN_POUSO_MS 50L

// Le `skips` e `pending`. Itens com inicio < 0 ou fim <= inicio ficam de fora. Ordenado por
// inicio. Devolve quantos, ou -1 quando o texto nao e um objeto JSON.
int clean_extrair(const char *json, CleanItem *out, int max);
// 1 quando `s` e uma impressao digital valida: exatamente 16 digitos hex minusculos.
int clean_ref_id_valido(const char *s);
// A razao de quadros entre esta copia e a marcada (23,976/25, 25/23,976, 24/25, 25/24, a
// 0,3 %), ou 1,0. Duracoes em segundos; 0 = desconhecida.
double clean_escala(double dur_copia_s, double dur_marcada_s);
// A cena a tratar em `pos_ms` (indice), ou -1. Infantil: todas, menos as nao confirmadas de
// um so espectador (criancas 0); adulto: todas menos as disputadas. `destino_ms` = onde o
// pulo cai, passando pelas cenas que se encostam; com dur_ms > 0, no maximo dur_ms - 1 s.
int clean_cena_ativa(const CleanItem *v, int n, long pos_ms, double escala, int infantil,
                     long dur_ms, long *destino_ms);
// As cenas da IA de outras TVs (`aiScenes`: [{refId,startMs,endMs,kind}]): refId valido e
// kind kissing/nudity/sex; ordenadas. Devolve quantas.
int clean_ia_extrair(const char *json, CleanItem *out, int max);
// A cena da IA a COBRIR em `pos_ms` (adulto: todas; infantil: so nudez), fora das dispensadas e
// de onde clean_cena_ativa age; *fim_ms = o fim com a margem. -1 = nenhuma.
int clean_coberta(const CleanItem *v, int n, long pos_ms, int infantil, const unsigned char *dispensada, long *fim_ms);
// 1 quando uma palavra marcada esta tocando em `pos_ms` (todos os perfis).
int clean_mudo_ativo(const CleanItem *v, int n, long pos_ms, double escala);

#endif
