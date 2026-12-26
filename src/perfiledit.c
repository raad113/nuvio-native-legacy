// See perfiledit.h.
#include "perfiledit.h"
#include "js.h"
#include "jsw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int indiceDe(const char *p, const char *f) {
  int i = (int)js_num(p, f, "profile_index", 0);
  return i > 0 ? i : 0;
}

int perfiledit_conta(const char *resposta) {
  int n = 0;
  const char *p;
  if (!resposta) return 0;
  for (p = js_raiz_array(resposta); p; p = js_prox(js_fim(p))) if (indiceDe(p, js_fim(p))) n++;
  return n;
}

int perfiledit_tem(const char *resposta, int indice) {
  const char *p;
  if (!resposta || indice <= 0) return 0;
  for (p = js_raiz_array(resposta); p; p = js_prox(js_fim(p))) if (indiceDe(p, js_fim(p)) == indice) return 1;
  return 0;
}

int perfiledit_livre(const char *resposta) {
  int i, n = perfiledit_conta(resposta);
  if (n <= 0 || n >= PERFILEDIT_MAX) return 0;
  for (i = 2; i <= PERFILEDIT_MAX; i++) if (!perfiledit_tem(resposta, i)) return i;
  return 0;
}

// A field exactly as it came; null when it's missing. A value that doesn't fit stops the whole change (dropping
// a field would erase it in the account).
static int repassar(Jsw *w, const char *p, const char *f, const char *campo) {
  char b[4096];
  jsw_chave(w, campo);
  if (js_bruto(p, f, campo, b, sizeof b)) { jsw_bruto(w, b); return 1; }
  jsw_nulo(w);
  return !js_tem(p, f, campo);
}

static int repassarBool(Jsw *w, const char *p, const char *f, const char *campo) {
  char b[16];
  jsw_cb(w, campo, js_bruto(p, f, campo, b, sizeof b) && !strcmp(b, "true"));
  return 1;
}

static int temTexto(const char *s) {
  for (; s && *s; s++) if (*s != ' ') return 1;
  return 0;
}

char *perfiledit_corpo(const char *resposta, int acao, const PerfilEd *e, const char *cliente) {
  Jsw w;
  const char *p;
  char *r = NULL;
  int ok = 1, maior = PERFILEDIT_MAX;
  if (!e || perfiledit_conta(resposta) <= 0) return NULL;
  if (acao == PERFILEDIT_CRIAR) {
    if (e->indice < 2 || e->indice > PERFILEDIT_MAX || perfiledit_tem(resposta, e->indice)) return NULL;
  } else if (!perfiledit_tem(resposta, e->indice)) return NULL;
  if (acao == PERFILEDIT_APAGAR) {
    if (e->indice == 1) return NULL;
    for (p = js_raiz_array(resposta); p; p = js_prox(js_fim(p))) {
      char b[16];
      if (indiceDe(p, js_fim(p)) == e->indice && js_bruto(p, js_fim(p), "is_primary", b, sizeof b) && !strcmp(b, "true"))
        return NULL;
    }
  } else if (!temTexto(e->nome)) return NULL;

  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_chave(&w, "p_profiles");
  jsw_arr_ini(&w);
  for (p = js_raiz_array(resposta); p; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    int i = indiceDe(p, f), editar = acao == PERFILEDIT_EDITAR && i == e->indice;
    if (!i) { ok = 0; break; }            // a row that can't be read would be deleted by the push
    if (acao == PERFILEDIT_APAGAR && i == e->indice) continue;
    if (i > maior) maior = i;
    jsw_obj_ini(&w);
    jsw_ci(&w, "profile_index", i);
    if (editar) { jsw_cs(&w, "name", e->nome); jsw_cs(&w, "avatar_color_hex", e->cor); }
    else ok &= repassar(&w, p, f, "name") & repassar(&w, p, f, "avatar_color_hex");
    repassarBool(&w, p, f, "uses_primary_addons");
    repassarBool(&w, p, f, "uses_primary_plugins");
    ok &= repassar(&w, p, f, "avatar_id");
    ok &= repassar(&w, p, f, "avatar_url");
    ok &= repassar(&w, p, f, "profile_background_id");
    ok &= repassar(&w, p, f, "profile_background_url");
    jsw_obj_fim(&w);
  }
  if (acao == PERFILEDIT_CRIAR) {
    jsw_obj_ini(&w);
    jsw_ci(&w, "profile_index", e->indice);
    jsw_cs(&w, "name", e->nome);
    jsw_cs(&w, "avatar_color_hex", e->cor);
    jsw_cb(&w, "uses_primary_addons", e->addonsDoPrincipal);
    jsw_cb(&w, "uses_primary_plugins", e->addonsDoPrincipal);
    jsw_chave(&w, "avatar_id"); jsw_nulo(&w);
    jsw_chave(&w, "avatar_url"); jsw_nulo(&w);
    jsw_chave(&w, "profile_background_id"); jsw_nulo(&w);
    jsw_chave(&w, "profile_background_url"); jsw_nulo(&w);
    jsw_obj_fim(&w);
  }
  jsw_arr_fim(&w);
  jsw_ci(&w, "p_client_max_profiles", maior);
  if (cliente && cliente[0]) jsw_cs(&w, "p_origin_client_id", cliente);
  jsw_obj_fim(&w);
  { const char *t = jsw_texto_final(&w);
    if (ok && t) r = strdup(t); }
  jsw_livre(&w);
  return r;
}

int perfiledit_confere(const char *resposta, int acao, const PerfilEd *e) {
  const char *p;
  if (!e || perfiledit_conta(resposta) <= 0) return 0;
  if (acao == PERFILEDIT_APAGAR) return !perfiledit_tem(resposta, e->indice);
  for (p = js_raiz_array(resposta); p; p = js_prox(js_fim(p))) {
    char nome[64] = "";
    if (indiceDe(p, js_fim(p)) != e->indice) continue;
    js_texto(p, js_fim(p), "name", nome, sizeof nome);
    return !strcmp(nome, e->nome);
  }
  return 0;
}

int perfiledit_arquivo_de(const char *nome, int indice) {
  char m[16];
  const char *p = nome;
  size_t n;
  if (!nome || indice <= 0) return 0;
  n = (size_t)snprintf(m, sizeof m, "-p%d", indice);
  while ((p = strstr(p, m)) != NULL) {
    p += n;
    if (*p < '0' || *p > '9') return 1;
  }
  return 0;
}
