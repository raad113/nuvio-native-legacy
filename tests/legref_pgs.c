// Legenda de IMAGEM (PGS) como referencia do AutoSync: MKV reais de mkvmerge (comprimido) e ffmpeg.
//   bash tests/legref_pgs.sh
#include "autosync.h"
#include "legref.h"
#include "rede.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
const char *i18n(const char *s) { return s; }
char *rede_baixar_bin(const char *url, int s, long *n) { (void)url; (void)s; (void)n; return NULL; }
unsigned rede_pedido_capacidades(void) { return REDE_CAP_JOB; }
int rede_pedir(const RedePedido *p, RedeResposta *r) { (void)p; memset(r, 0, sizeof *r); r->erro = REDE_INDISPONIVEL; return 0; }
void rede_resposta_limpar(RedeResposta *r) { (void)r; }
static unsigned char *lerArquivo(void *u, const char *url, long long ini, long n, long *tam, int *status, int (*parar)(void *), void *pu) {
  FILE *f = fopen(url, "rb"); long long total; unsigned char *b; (void)u; (void)parar; (void)pu;
  if (!f) { *status = 404; return NULL; }
  fseek(f, 0, SEEK_END); total = ftell(f);
  if (ini >= total) { fclose(f); *status = 416; return NULL; }
  if (ini + n > total) n = (long)(total - ini);
  b = malloc((size_t)n + 1); fseek(f, (long)ini, SEEK_SET); *tam = (long)fread(b, 1, (size_t)n, f); fclose(f);
  *status = 206; return b;
}
static LegendaDocumento *srt(const char *c) {
  FILE *f = fopen(c, "rb"); char *b = calloc(1, 4 << 20); LegendaDocumentoInfo i; LegendaDocumento *d;
  assert(f); (void)!fread(b, 1, (4 << 20) - 1, f); fclose(f);
  memset(&i, 0, sizeof i); i.sessao = 1; i.flags = LEGENDA_DOC_COMPLETO; snprintf(i.idioma, sizeof i.idioma, "ar");
  snprintf(i.identidade, sizeof i.identidade, "%.60s", c);
  d = legenda_documento_criar(b, &i); assert(d); free(b); return d;
}
int main(int argc, char **argv) {   // verdade.srt ext.srt a.mkv [b.mkv ...]
  LegendaDocumento *v = srt(argv[1]), *ext = srt(argv[2]); int nv = 0; const LegendaCue *cv = legenda_documento_dados(v, &nv);
  for (int a = 3; a < argc; a++) {
    LegRef *r = legref_criar(lerArquivo, NULL); LegRefOrcamento o = { 12LL << 20, 6000, 0 }; LegRefStatus s;
    uint64_t id = legref_pedir(r, argv[a], 1, "ar", NULL, 0, &o); assert(id);
    do { usleep(1000); s = legref_status(r); } while (s.pedido != id || s.fase == LEGREF_LENDO);
    LegendaDocumento *d = legref_tomar(r, id); int n = 0, certas = 0;
    printf("%s: fase=%d motivo=%s codec=%s pedidos=%d\n", strrchr(argv[a], '/'), s.fase, legref_motivo(s.motivo), s.codec, s.pedidos);
    assert(s.fase == LEGREF_PRONTO && d && !strcmp(s.codec, "S_HDMV/PGS"));
    const LegendaCue *c = legenda_documento_dados(d, &n);
    for (int i = 0; i < nv; i++) for (int k = 0; k < n; k++)
      if (fabs(c[k].inicio - cv[i].inicio) < 0.01 && fabs(c[k].fim - cv[i].fim) < 0.01) { certas++; break; }
    printf("  falas %d de %d, com inicio e fim certos: %d\n", n, nv, certas);
    for (int i = 0, k; i < nv; i++) { for (k = 0; k < n && fabs(c[k].inicio - cv[i].inicio) >= 0.01; k++) {}
      if (k == n) printf("  falta %.3f-%.3f\n", cv[i].inicio, cv[i].fim); else if (fabs(c[k].fim - cv[i].fim) >= 0.01) printf("  fim %.3f-%.3f lido %.3f\n", cv[i].inicio, cv[i].fim, c[k].fim); }
    fflush(stdout);
    assert(abs(n - nv) <= nv / 50 && certas >= nv * 97 / 100);
    assert(s.pedidos < 2 * nv);
    AutoSyncConfig cf = autosync_config(AUTOSYNC_QUICK);
    AutoSyncResultado e = autosync_comparar(ext, d, &cf, NULL, NULL);
    printf("  sync: %s offset=%d ms confianca=%.2f\n", autosync_motivo(e.motivo), e.offsetMs, e.confianca);
    assert(e.estado == AUTOSYNC_ACCEPTED && abs(e.offsetMs - 2500) < 60);
    legenda_documento_liberar(d); legref_destruir(r);
  }
  legenda_documento_liberar(v); legenda_documento_liberar(ext);
  puts("legref_pgs: ok"); return 0;
}
