// Stand-ins for what src/descoberta.c also calls and the Continue Watching harnesses do not test: the
// Schedule knows nothing, no Arabic texts, no fixed collections, no network. Weak: a test may bring its own.
#include "addons.h"
#include "agenda.h"
#include "arabe.h"
#include "colfixas.h"
#include "ordempadrao.h"
#include <string.h>
#define F __attribute__((weak))
F int addons_identidade_recebida(const char *b, unsigned v, uint64_t s, const char *c) { (void)b; (void)v; (void)s; (void)c; return 0; }
F int agenda_dias(const char *iso) { (void)iso; return AG_SEM_DATA; }
F int agenda_registro_em(const char *i, AgItem *d) { (void)i; (void)d; return 0; }
F int agenda_seguinte(const char *i, int t, int e, int *pt, int *pe, long long *ms) { (void)i; (void)t; (void)e; (void)pt; (void)pe; (void)ms; return 0; }
F void agenda_seguir(const char *i) { (void)i; }
F int ajustes_fonte_biblioteca(void) { return 0; }
F int ajustes_itens_fileira(void) { return 20; }
F int ajustes_nota_episodio(int f) { (void)f; return 0; }
F int ajustes_ocultar_nao_lancados(void) { return 0; }
F int arabe_aplicar(CatItem *c) { (void)c; return 0; }
F const char *arabe_lingua(const char *i, const char *t, const char *n) { (void)i; (void)t; return n; }
F void arabe_pedir_lote(const CatItem *v, int n) { (void)v; (void)n; }
F int arabe_titulo_tmdb(const char *p, const char *f, char *d, size_t n) { (void)p; (void)f; (void)d; (void)n; return 0; }
F void colfixa_chave(const ColFixa *f, char *d, size_t n) { (void)f; if (n) d[0] = 0; }
F int colfixa_fonte(const char *i, ColSource *o) { (void)i; (void)o; return 0; }
F void colfixa_id(const ColFixa *f, char *d, size_t n) { (void)f; if (n) d[0] = 0; }
F int colfixa_item(int i, ColFixa *o) { (void)i; (void)o; return 0; }
F int colfixa_n(void) { return 0; }
F char *dados_caminho(char *d, unsigned t, const char *n) { (void)n; if (t) d[0] = 0; return d; }
F int fil_marcar_declaradas(const char *const *c, int n, int p) { (void)c; (void)n; (void)p; return 0; }
F int metaep_tvdb_video(const char *v, const char *f) { (void)v; (void)f; return 0; }
F void ordem_padrao_aplicar(const char *const *c, int *o, int n) { (void)c; (void)o; (void)n; }
F char *rede_baixar_st(const char *u, int t, const char *const *c, int *st) { (void)u; (void)t; (void)c; if (st) *st = 0; return NULL; }
F int prox_indice_seguinte(const CatEp *e, int n, int t, int ep) { (void)e; (void)n; (void)t; (void)ep; return -1; }
F int addons_fornece(int i, int o) { (void)i; (void)o; return 0; }
F int addons_sondado(int i) { (void)i; return 0; }
F int vistoep_estado(const char *i, int t, int e) { (void)i; (void)t; (void)e; return -1; }
