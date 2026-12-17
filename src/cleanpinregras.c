// Ver cleanpinregras.h.
#include "cleanpinregras.h"
#include "js.h"
#include <stdio.h>
#include <string.h>

static const char LINHAS[3][4] = { "123", "456", "789" };

void cp_iniciar(CpDial *d) { memset(d, 0, sizeof *d); }
void cp_limpar(CpDial *d) { d->n = 0; memset(d->pin, 0, sizeof d->pin); }

static int entrar(CpDial *d, char c) {
  if (d->n >= CP_PIN_LEN) return CP_NADA;
  d->pin[d->n++] = c; d->pin[d->n] = 0;
  return d->n == CP_PIN_LEN ? CP_COMPLETO : CP_DIGITO;
}

int cp_tecla(CpDial *d, int t) {
  if (t >= '0' && t <= '9') return entrar(d, (char)t);
  switch (t) {
    case CP_VOLTAR:
      if (d->n == 0) return CP_FECHAR;
      if (d->n >= CP_PIN_LEN) return CP_NADA;   // conferindo: nada muda
      d->pin[--d->n] = 0; return CP_APAGOU;
    case CP_CIMA:
      if (d->n >= CP_PIN_LEN || d->linha == 0) return CP_NADA;
      d->linha--; return CP_LINHA;
    case CP_BAIXO:
      if (d->linha == 2) return entrar(d, '0');
      if (d->n >= CP_PIN_LEN) return CP_NADA;
      d->linha++; return CP_LINHA;
    case CP_ESQ: return entrar(d, LINHAS[d->linha][0]);
    case CP_OK:  return entrar(d, LINHAS[d->linha][1]);
    case CP_DIR: return entrar(d, LINHAS[d->linha][2]);
  }
  return CP_NADA;
}

static int ehImdb(const char *s) {
  if (s[0] != 't' || s[1] != 't' || !s[2]) return 0;
  for (const char *p = s + 2; *p; p++) if (*p < '0' || *p > '9') return 0;
  return 1;
}

int cp_ids_catalogo(const char *json, char ids[][16], int max) {
  int n = 0;
  for (const char *p = json ? js_array(json, NULL, "metas") : NULL; p && n < max; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    if (!f || *p != '{') continue;
    char id[32] = "";
    js_texto(p, f, "id", id, sizeof id);
    if (ehImdb(id) && strlen(id) < 16) snprintf(ids[n++], 16, "%s", id);
  }
  return n;
}

static int tem(char v[][16], int n, const char *id) { for (int i = 0; i < n; i++) if (!strcmp(v[i], id)) return 1; return 0; }

int cp_misturar(char a[][16], int na, char b[][16], int nb, char c[][16], int nc,
                const char (*fora)[16], int nfora, char out[][16], int max) {
  int n = 0, m = na > nb ? na : nb; if (nc > m) m = nc;
  for (int i = 0; i < m; i++) {
    const char *cand[3] = { i < na ? a[i] : NULL, i < nb ? b[i] : NULL, i < nc ? c[i] : NULL };
    for (int k = 0; k < 3 && n < max; k++) {
      if (!cand[k] || tem(out, n, cand[k])) continue;
      int bloq = 0;
      for (int f = 0; f < nfora && !bloq; f++) bloq = !strcmp(fora[f], cand[k]);
      if (!bloq) snprintf(out[n++], 16, "%s", cand[k]);
    }
  }
  return n;
}
