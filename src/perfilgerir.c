// See perfilgerir.h.
#include "perfilgerir.h"
#include "perfiledit.h"
#include "perfis.h"
#include "perfilinfantil.h"
#include "admin.h"
#include "ajustes.h"
#include "anim.h"
#include "contapend.h"
#include "dados.h"
#include "descoberta.h"
#include "gfx.h"
#include "idioma.h"
#include "js.h"
#include "jsw.h"
#include "layout.h"
#include "plrui.h"
#include "ponteiro.h"
#include "progresso.h"
#include "psparede.h"
#include "sessao.h"
#include "teclado.h"
#include "text.h"
#ifdef NV_ANDROID
#include "androidcache.h"
#endif
#include <dirent.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { P_FECHADO = 0, P_MENU, P_FORM, P_CONFIRMA, P_OCUPADO, P_ERRO };
enum { M_ABRIR = 1, M_EDITAR, M_INFANTIL, M_PIN, M_APAGAR };
enum { L_NOME = 0, L_COR, L_QUEM, L_ADDONS, L_PIN, L_BOTOES, L_N };
enum { T_CRIAR = PERFILEDIT_CRIAR, T_EDITAR = PERFILEDIT_EDITAR, T_APAGAR = PERFILEDIT_APAGAR, T_POR_PIN, T_TIRAR_PIN };
enum { R_NADA = 0, R_OK, R_REDE, R_CHEIO, R_RECUSOU };

static const char *CORES[] = { "#1E88E5", "#8E5BD0", "#E8963A", "#35A56B", "#D64F6A" };
#define N_CORES 5
#define NOME_BYTES 40
static const char *ALFA_NOME = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -'.";

static int painel, painelAntes, usado;
static int foco;                  // line of the menu / form / confirmation
static int botao;                 // 0 Cancel, 1 Create or Save
static float anim;
static int soltar;                // the OK that opened the menu is still down
static Uint32 soltarVisto;

static int alvo;                  // profile_index of the menu; 0 = a new one
static char alvoNome[64];
static struct { char nome[64], corOriginal[10]; int cor, infantil, addons, pin; } f;
static int teclaPara;             // 1 the name, 2 this TV's administrator PIN

static int acaoPend;              // M_* or T_CRIAR+100 waiting for the administrator's PIN
#define ACAO_NOVO 100
static int pedPin, pedPinIndice, pinDado, pedAbrir, pedFoco;
static int pinDe;                 // profile whose PIN is being made or removed

static char aviso[96];
static Uint32 avisoAte, relogio;
static const char *erroTexto;

// --- The work with the account, off the drawing thread ---------------------------
typedef struct { int acao; PerfilEd e; char pin[16]; unsigned ger; } Tarefa;
static _Atomic int resultado;
static _Atomic int resIndice;
static _Atomic unsigned geracao;
static Tarefa feita;              // what was asked, for the drawing thread (no PIN in it)

static char *rpcTentar(const char *funcao, const char *corpo, int vezes, int *st) {
  char *r = NULL;
  int i;
  for (i = 0; i < vezes; i++) {
    if (i) SDL_Delay(800);
    free(r);
    *st = 0;
    r = sessao_rpc(funcao, corpo, st);
    if (*st >= 200 && *st < 300) return r ? r : strdup("");
    if (*st >= 400 && *st < 500 && *st != 401 && *st != 408 && *st != 429) break;   // refused: asking again won't help
  }
  // The answer of a refusal can repeat what was sent (a PIN, a name): only the code is written down.
  printf("[perfis] %s: HTTP %d\n", funcao, *st); fflush(stdout);
  free(r);
  return NULL;
}

static int apagarDadosDaConta(int indice) {
  Jsw w;
  int st = 0;
  char *r = NULL;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_ci(&w, "p_profile_id", indice);
  jsw_cs(&w, "p_origin_client_id", dados_cliente_id());
  jsw_obj_fim(&w);
  if (jsw_texto_final(&w)) r = rpcTentar("sync_delete_profile_data", jsw_texto_final(&w), 3, &st);
  jsw_livre(&w);
  if (!r) return 0;
  free(r);
  return 1;
}

static int mudarLista(Tarefa *t) {
  int st = 0, ok = 0, i;
  char *conta = rpcTentar("sync_pull_profiles", "{}", 3, &st), *corpo, *r;
  if (!conta || perfiledit_conta(conta) <= 0) { free(conta); return R_REDE; }
  if (t->acao == T_CRIAR) {
    t->e.indice = perfiledit_livre(conta);
    if (!t->e.indice) { free(conta); return R_CHEIO; }
    // The number may have belonged to a deleted profile: its history must not show up in the new one.
    if (!apagarDadosDaConta(t->e.indice)) { free(conta); return R_REDE; }
  } else if (!perfiledit_tem(conta, t->e.indice)) {
    // Already gone (deleted on another device)
    free(conta);
    return t->acao == T_APAGAR ? R_OK : R_RECUSOU;
  }
  corpo = perfiledit_corpo(conta, t->acao, &t->e, dados_cliente_id());
  free(conta);
  if (!corpo) return R_RECUSOU;
  r = rpcTentar("sync_push_profiles", corpo, 3, &st);
  free(corpo); free(r);
  // What counts is the account's list, not the answer to the push (which can get lost on the way).
  for (i = 0; i < 2 && !ok; i++) {
    int st2 = 0;
    char *d = rpcTentar("sync_pull_profiles", "{}", 2, &st2);
    if (d) { ok = perfiledit_confere(d, t->acao, &t->e); free(d); if (!ok) SDL_Delay(600); }
    else if (st >= 200 && st < 300) { ok = 1; }
  }
  if (!ok) return st >= 400 && st < 500 ? R_RECUSOU : R_REDE;
  if (t->acao == T_APAGAR) apagarDadosDaConta(t->e.indice);   // if it fails, making a new one with this number clears it
  return R_OK;
}

static int mudarPin(Tarefa *t) {
  Jsw w;
  int st = 0;
  char *r = NULL;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_ci(&w, "p_profile_id", t->e.indice);
  jsw_cs(&w, t->acao == T_POR_PIN ? "p_pin" : "p_current_pin", t->pin);
  jsw_obj_fim(&w);
  if (jsw_texto_final(&w))
    r = rpcTentar(t->acao == T_POR_PIN ? "set_profile_pin" : "clear_profile_pin", jsw_texto_final(&w), 2, &st);
  if (w.p) memset(w.p, 0, w.n);
  jsw_livre(&w);
  memset(t->pin, 0, sizeof t->pin);
  if (!r) return st >= 400 && st < 500 ? R_RECUSOU : R_REDE;
  free(r);
  return R_OK;
}

static void *trabalho(void *u) {
  Tarefa *t = u;
  int r = t->acao == T_POR_PIN || t->acao == T_TIRAR_PIN ? mudarPin(t) : mudarLista(t);
  if (r == R_OK) { perfis_lista_mudou(); perfis_puxar(); }
  if (t->ger == atomic_load(&geracao)) {
    atomic_store(&resIndice, t->e.indice);
    atomic_store(&resultado, r);
  }
  memset(t, 0, sizeof *t);
  free(t);
  return NULL;
}

static void abrirPainel(int p, int focoEm) { painel = p; foco = focoEm; usado = 1; }

static void erro(const char *texto) {
  erroTexto = texto;
  painelAntes = painel == P_OCUPADO ? P_FECHADO : painel;
  abrirPainel(P_ERRO, 0);
}

static void comecar(int acao, const char *pin) {
  pthread_t fio;
  Tarefa *t = calloc(1, sizeof *t);
  if (!t) return;
  t->acao = acao;
  t->ger = atomic_fetch_add(&geracao, 1) + 1;
  if (acao == T_POR_PIN || acao == T_TIRAR_PIN) {
    t->e.indice = pinDe;
    snprintf(t->pin, sizeof t->pin, "%s", pin ? pin : "");
  } else {
    t->e.indice = alvo;
    snprintf(t->e.nome, sizeof t->e.nome, "%s", f.nome);
    snprintf(t->e.cor, sizeof t->e.cor, "%s", f.cor >= 0 && f.cor < N_CORES ? CORES[f.cor] : f.corOriginal);
    t->e.addonsDoPrincipal = f.addons;
  }
  feita = *t;
  memset(feita.pin, 0, sizeof feita.pin);
  atomic_store(&resultado, R_NADA);
  abrirPainel(P_OCUPADO, 0);
  if (pthread_create(&fio, NULL, trabalho, t) == 0) { pthread_detach(fio); return; }
  memset(t, 0, sizeof *t);
  free(t);
  erro("Não foi possível agora. Tente de novo.");
}

// --- This TV's own data of a deleted or reused number ------------------------------
static void apagarArquivosEm(const char *dir, int indice, const char *comeco) {
  char nomes[64][128];
  int n, i;
  if (!dir || !dir[0]) return;
  do {   // the names first: removing while reading a folder can skip some
    DIR *d = opendir(dir);
    struct dirent *e;
    int apagou = 0;
    n = 0;
    if (!d) return;
    while (n < 64 && (e = readdir(d)))
      if (perfiledit_arquivo_de(e->d_name, indice) && !strncmp(e->d_name, comeco, strlen(comeco)) && strlen(e->d_name) < sizeof nomes[0])
        snprintf(nomes[n++], sizeof nomes[0], "%s", e->d_name);
    closedir(d);
    for (i = 0; i < n; i++) apagou += dados_apagar(nomes[i]);
    if (!apagou) break;
  } while (n == 64);
}
static void apagarArquivos(int indice, const char *comeco) {
  apagarArquivosEm(dados_dir(), indice, comeco);
#ifdef NV_ANDROID
  apagarArquivosEm(nv_android_cache_dir(), indice, comeco);
#endif
}
static void apagarDadosDaTv(int indice) {
  if (indice <= 1) return;
  apagarArquivos(indice, "");
  prog_esquecer_perfil(indice);
  contapend_esquecer_perfil(indice);
  psparede_esquecer_perfil(indice);
  perfil_ajustes_travar(indice, 0);
  perfil_infantil_definir(indice, 0);
  perfis_addons_proprios_definir(indice, 0);
}

static void marcarInfantil(int indice, int liga) {
  if (!liga) perfil_ajustes_travar(indice, 0);
  if (!perfil_infantil_definir(indice, liga)) return;
  if (liga) ajustes_padroes_infantis(indice);
  // The saved Home was made with the other rule (films not for children)
  apagarArquivos(indice, "catalogo-");
  if (indice == perfis_ativo()) desc_repetir();
}

static void avisar(const char *texto) {
  snprintf(aviso, sizeof aviso, "%s", i18n(texto));
  avisoAte = relogio + 6000u;
}

static const ContaPerfil *perfilDe(int indice) {
  int i;
  for (i = 0; i < perfis_n(); i++) { const ContaPerfil *p = perfis_item(i); if (p && p->indice == indice) return p; }
  return NULL;
}

static void terminou(int r) {
  int indice = atomic_load(&resIndice);
  atomic_store(&resultado, R_NADA);
  painel = P_FECHADO;
  if (r != R_OK) {
    printf("[perfis] change %d not made (%d)\n", feita.acao, r); fflush(stdout);
    if (feita.acao == T_CRIAR || feita.acao == T_EDITAR) painel = P_FORM;   // what was filled in stays
    erro(r == R_CHEIO ? "Esta conta já tem 6 perfis, que é o máximo." :
         r == R_REDE ? "Não foi possível falar com a sua conta Nuvio. Verifique a internet e tente de novo." :
                       "A conta Nuvio não aceitou a mudança. Tente de novo mais tarde.");
    return;
  }
  printf("[perfis] change %d made on profile %d\n", feita.acao, indice); fflush(stdout);
  switch (feita.acao) {
    case T_CRIAR:
      apagarDadosDaTv(indice);
      perfis_addons_proprios_definir(indice, !f.addons);
      marcarInfantil(indice, f.infantil);
      pedFoco = indice;
      avisar("Perfil criado");
      if (f.pin) { pinDe = indice; pedPin = PERIN_NOVO; pedPinIndice = indice; }
      break;
    case T_EDITAR: pedFoco = indice; avisar("Perfil salvo"); break;
    case T_APAGAR: apagarDadosDaTv(indice); pedFoco = perfis_principal(); avisar("Perfil excluído"); break;
    case T_POR_PIN: pedFoco = indice; avisar("PIN criado. Ele será pedido ao abrir este perfil."); break;
    case T_TIRAR_PIN: pedFoco = indice; avisar("PIN removido"); break;
  }
}

// --- Menu and form -------------------------------------------------------------------
static int principalAlvo(void) { return alvo == perfis_principal() || alvo == 1; }

static int menuLinhas(int *L) {
  int n = 0;
  L[n++] = M_ABRIR;
  L[n++] = M_EDITAR;
  if (!principalAlvo() || perfil_infantil(alvo)) L[n++] = M_INFANTIL;
  L[n++] = M_PIN;
  if (!principalAlvo()) L[n++] = M_APAGAR;
  return n;
}
static const char *menuTexto(int m) {
  const ContaPerfil *p = perfilDe(alvo);
  switch (m) {
    case M_ABRIR: return "Abrir";
    case M_EDITAR: return "Editar nome e cor";
    case M_INFANTIL: return perfil_infantil(alvo) ? "Mudar para perfil de adultos" : "Mudar para perfil infantil";
    case M_PIN: return p && p->temPin ? "Remover o PIN" : "Criar um PIN (senha)";
    default: return "Excluir perfil";
  }
}

static void formAbrir(void) {
  const ContaPerfil *p = alvo ? perfilDe(alvo) : NULL;
  int i;
  memset(&f, 0, sizeof f);
  f.infantil = 1; f.addons = 1;
  if (p) {
    snprintf(f.nome, sizeof f.nome, "%s", p->nome);
    snprintf(f.corOriginal, sizeof f.corOriginal, "%s", p->corHex);
    f.cor = -1;   // a colour chosen elsewhere stays until another is picked
    for (i = 0; i < N_CORES; i++) if (!strcasecmp(p->corHex, CORES[i])) f.cor = i;
  } else {
    // The first colour nobody uses
    for (f.cor = 0; f.cor < N_CORES; f.cor++) {
      int usada = 0;
      for (i = 0; i < perfis_n(); i++) usada |= !strcasecmp(perfis_item(i)->corHex, CORES[f.cor]);
      if (!usada) break;
    }
    if (f.cor >= N_CORES) f.cor = 0;
  }
  botao = 1;
  abrirPainel(P_FORM, L_NOME);
}

static void executar(int acao) {
  switch (acao) {
    case ACAO_NOVO: alvo = 0; formAbrir(); break;
    case M_EDITAR: formAbrir(); break;
    case M_INFANTIL: {
      int liga = !perfil_infantil(alvo);
      marcarInfantil(alvo, liga);
      painel = P_FECHADO;
      avisar(liga ? "Agora é um perfil infantil" : "Agora é um perfil de adultos");
      break; }
    case M_PIN: {
      const ContaPerfil *p = perfilDe(alvo);
      if (!p) { painel = P_FECHADO; break; }
      pinDe = alvo;
      pedPin = p->temPin ? PERIN_ATUAL : PERIN_NOVO;
      pedPinIndice = alvo;
      break; }
    case M_APAGAR: abrirPainel(P_CONFIRMA, 0); break;
  }
}

// The administrator's PIN: the main profile's when it has one, else this TV's own (Settings), else nothing.
static void exigir(int acao) {
  const ContaPerfil *p = perfilDe(perfis_principal());
  acaoPend = acao;
  if (p && p->temPin) { pedPin = PERIN_ADMIN; pedPinIndice = p->indice; usado = 1; return; }
  if (admin_pin_definido()) {
    teclado_abrir_com("PIN de administrador", "O PIN de administrador desta TV.", ADMIN_PIN_MAX, "0123456789", NULL);
    teclado_tipo(TECLADO_TIPO_SENHA);
    teclado_mascarar(1);
    teclaPara = 2; usado = 1;
    return;
  }
  acaoPend = 0;
  executar(acao);
}

static void menuEscolher(int m) {
  const ContaPerfil *p = perfilDe(alvo);
  if (!p) { painel = P_FECHADO; return; }
  if (m == M_ABRIR) { painel = P_FECHADO; pedAbrir = alvo; }
  else if (m == M_INFANTIL && !perfil_infantil(alvo)) executar(m);   // safer: anyone may
  else if (m == M_PIN && p->temPin) executar(m);   // its own PIN is asked
  else exigir(m);
}

static void pedirNome(void) {
  teclado_abrir_com("Nome do perfil", alvo ? "" : "Quem vai usar este perfil?", NOME_BYTES, ALFA_NOME, f.nome);
  teclado_aceitar_utf8(1);
  teclaPara = 1;
}

static void salvarForm(void) {
  const char *p = f.nome;
  while (*p == ' ') p++;
  if (!*p) { foco = L_NOME; pedirNome(); return; }
  comecar(alvo ? T_EDITAR : T_CRIAR, NULL);
}

static int linhaExiste(int l) { return !alvo || l == L_NOME || l == L_COR || l == L_BOTOES; }

static void formMover(int d) {
  int l = foco + d;
  while (l >= 0 && l < L_N && !linhaExiste(l)) l += d;
  if (l >= 0 && l < L_N) foco = l;
}
static void formLado(int d) {
  switch (foco) {
    case L_COR:
      if (f.cor < 0) f.cor = d > 0 ? 0 : N_CORES - 1;
      else if (f.cor + d >= 0 && f.cor + d < N_CORES) f.cor += d;
      break;
    case L_QUEM: f.infantil = d < 0; break;
    case L_ADDONS: f.addons = d < 0; break;
    case L_PIN: f.pin = d > 0; break;
    case L_BOTOES: botao = d > 0; break;
  }
}
static void formOk(void) {
  switch (foco) {
    case L_NOME: pedirNome(); break;
    case L_COR: formMover(1); break;
    case L_QUEM: f.infantil = !f.infantil; break;
    case L_ADDONS: f.addons = !f.addons; break;
    case L_PIN: f.pin = !f.pin; break;
    case L_BOTOES: if (botao) salvarForm(); else painel = P_FECHADO; break;
  }
}

static void confirmarExclusao(int sim) {
  painel = P_FECHADO;
  if (!sim) return;
  if (alvo == perfis_ativo()) perfis_largar_ativo();   // nothing more is written for it
  comecar(T_APAGAR, NULL);
}

// --- Interface -------------------------------------------------------------------------
void perfilgerir_iniciar(void) {
  atomic_fetch_add(&geracao, 1);
  painel = P_FECHADO; usado = 0; anim = 0; soltar = 0;
  acaoPend = pedPin = pedAbrir = pedFoco = 0; pinDado = 0;
  aviso[0] = 0;
  teclaPara = 0;
}
int perfilgerir_usado(void) { return usado; }
int perfilgerir_aberto(void) { return painel != P_FECHADO || teclaPara || pedPin || pinDado; }
int perfilgerir_pode_criar(void) { return perfis_n() > 0 && perfis_n() < PERFILEDIT_MAX; }
void perfilgerir_novo(void) { if (!perfilgerir_aberto() && perfilgerir_pode_criar()) { alvo = 0; exigir(ACAO_NOVO); } }
void perfilgerir_menu(int indice) {
  const ContaPerfil *p = perfilDe(indice);
  if (!p || perfilgerir_aberto()) return;
  alvo = indice;
  snprintf(alvoNome, sizeof alvoNome, "%s", p->nome);
  soltar = 1; soltarVisto = SDL_GetTicks();
  abrirPainel(P_MENU, 0);
}
int perfilgerir_pediu_abrir(void) { int v = pedAbrir; pedAbrir = 0; return v; }
int perfilgerir_pediu_foco(void) { int v = pedFoco; pedFoco = 0; return v; }
int perfilgerir_pediu_pin(int *indice) {
  int v = pedPin;
  if (v) { if (indice) *indice = pedPinIndice; pedPin = 0; pinDado = v; }
  return v;
}
void perfilgerir_pin_resposta(int ok, const char *pin) {
  int de = pinDado, acao = acaoPend;
  pinDado = 0;
  if (de == PERIN_ADMIN) { acaoPend = 0; if (ok) executar(acao); return; }
  if (!ok) { if (de == PERIN_NOVO && painel == P_FECHADO) avisar("Sem PIN. Você pode criar um segurando OK no perfil."); return; }
  if (de == PERIN_NOVO) comecar(T_POR_PIN, pin);
  else if (de == PERIN_ATUAL) comecar(T_TIRAR_PIN, pin);
}
const char *perfilgerir_aviso(Uint32 agora) { return aviso[0] && (Sint32)(avisoAte - agora) > 0 ? aviso : NULL; }

static int ehOk(SDL_Keycode k) { return k == SDLK_RETURN || k == SDLK_KP_ENTER; }
static int ehVoltar(SDL_Keycode k) { return k == SDLK_ESCAPE || k == SDLK_AC_BACK || k == SDLK_BACKSPACE; }

void perfilgerir_evento(const SDL_Event *e) {
  SDL_Keycode k;
  if (teclaPara) { if (teclado_aberto()) teclado_evento(e); return; }
  if (e->type == SDL_KEYUP && ehOk(e->key.keysym.sym)) { soltar = 0; return; }
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  if (ehOk(k)) {
    if (soltar) { soltarVisto = SDL_GetTicks(); return; }   // still the OK that opened the menu
    if (e->key.repeat) return;
  }
  switch (painel) {
    case P_MENU: {
      int L[8], n = menuLinhas(L);
      if (foco >= n) foco = n - 1;
      if (ehVoltar(k)) painel = P_FECHADO;
      else if (k == SDLK_UP) { if (foco > 0) foco--; }
      else if (k == SDLK_DOWN) { if (foco < n - 1) foco++; }
      else if (ehOk(k)) menuEscolher(L[foco]);
      break; }
    case P_FORM:
      if (ehVoltar(k)) painel = P_FECHADO;
      else if (k == SDLK_UP) formMover(-1);
      else if (k == SDLK_DOWN) formMover(1);
      else if (k == SDLK_LEFT) formLado(-1);
      else if (k == SDLK_RIGHT) formLado(1);
      else if (ehOk(k)) formOk();
      break;
    case P_CONFIRMA:
      if (ehVoltar(k)) painel = P_FECHADO;
      else if (k == SDLK_LEFT) foco = 0;
      else if (k == SDLK_RIGHT) foco = 1;
      else if (ehOk(k)) confirmarExclusao(foco == 1);
      break;
    case P_ERRO:
      if (ehVoltar(k) || ehOk(k)) { painel = painelAntes; foco = painel == P_FORM ? L_BOTOES : 0; }
      break;
    default: break;
  }
}

void perfilgerir_atualizar(float dt, Uint32 agora) {
  int r;
  relogio = agora;
  if (soltar && (Sint32)(agora - soltarVisto) > 900) soltar = 0;   // a remote that never says the key went up
  if (teclaPara) {
    int para = teclaPara;
    teclado_atualizar(dt, agora);
    r = teclado_resultado();
    if (r != TECLADO_NADA || !teclado_aberto()) {
      teclaPara = 0;
      if (para == 1 && r == TECLADO_PRONTO) {
        snprintf(f.nome, sizeof f.nome, "%s", teclado_texto());
        if (foco == L_NOME) formMover(1);
      } else if (para == 2) {
        int acao = acaoPend, ok = r == TECLADO_PRONTO && admin_pin_conferir(teclado_texto());
        acaoPend = 0;
        teclado_esquecer();
        if (ok) executar(acao);
        else if (r == TECLADO_PRONTO) erro("PIN incorreto");
      }
    }
  }
  r = atomic_load(&resultado);
  if (painel == P_OCUPADO && r) terminou(r);
  { float a = painel != P_FECHADO ? 1.0f : 0.0f;
    anim = anim_reduzida(anim_mola(anim, a, dt, NV_MOLA_TELA), a, ajustes_animacoes_reduzidas()); }
}

// --- Drawing -----------------------------------------------------------------------------
static void corHex(const char *h, float *r, float *g, float *b) {
  unsigned v = 0x1E88E5;
  if (h && h[0] == '#') sscanf(h + 1, "%6x", &v);
  *r = ((v >> 16) & 255) / 255.0f; *g = ((v >> 8) & 255) / 255.0f; *b = (v & 255) / 255.0f;
}

static void tocarLinha(int l, int b) { (void)b; if (!soltar) foco = l; }
static void tocarMenu(int l, int b) { int L[8], n = menuLinhas(L); (void)b; if (painel == P_MENU && l < n) { foco = l; menuEscolher(L[l]); } }
static void tocarForm(int l, int v) {
  if (painel != P_FORM || teclaPara) return;
  foco = l;
  if (l == L_NOME) pedirNome();
  else if (l == L_COR) f.cor = v;
  else if (l == L_QUEM) f.infantil = v;
  else if (l == L_ADDONS) f.addons = v;
  else if (l == L_PIN) f.pin = v;
  else { botao = v; formOk(); }
}
static void tocarConfirma(int s, int b) { (void)b; if (painel == P_CONFIRMA) confirmarExclusao(s); }
static void tocarErro(int a, int b) { (void)a; (void)b; if (painel == P_ERRO) { painel = painelAntes; foco = painel == P_FORM ? L_BOTOES : 0; } }

#define CHIP_H 62.0f
static float chipLargura(const char *s) { TxtLinha l = txt_linha(TXT_G23B, s, 255, 255, 255, 255); return (float)l.w + 64.0f; }
// `cheio` = the chosen value (accent); `anel` = the remote is here; `perigo` = red (Delete)
static float chip(float x, float yc, const char *s, int cheio, int anel, int perigo, float a) {
  float w = chipLargura(s), r, g, b;
  GfxRect c = { x, yc - CHIP_H * 0.5f, w, CHIP_H };
  TxtLinha l;
  int escuro;
  ajustes_acento(&r, &g, &b);
  if (perigo) { r = 0.90f; g = 0.36f; b = 0.38f; }
  escuro = cheio && 0.2126f * r + 0.7152f * g + 0.0722f * b > 0.45f;
  if (cheio) gfx_cor(c, 0.5f, r, g, b, a);
  else gfx_cor(c, 0.5f, 1, 1, 1, 0.10f * a);
  if (anel) gfx_anel_fora(c, 0.5f, 3.0f, 4.0f, 1, 1, 1, a);
  l = escuro ? txt_linha(TXT_G23B, s, 14, 18, 22, 255) : txt_linha(TXT_G23B, s, 240, 241, 246, 255);
  txt_desenhar_alpha(l, x + 32.0f, yc - (float)l.h * 0.5f, a);
  return w;
}

static void titulo(const char *s, float y, float a) {
  TxtLinha l = txt_linha_corta(TXT_TITULO1, s, 255, 255, 255, 255, NV_TELA_W - 300.0f);
  txt_desenhar_alpha(l, (NV_TELA_W - (float)l.w) * 0.5f, y + 26.0f - (float)l.h * 0.5f, a);   // Arabic lines are taller
}

static void linhaRotulo(float x, float yc, const char *rot, const char *apoio, float larg, float a) {
  TxtLinha l = txt_linha(TXT_BODY, rot, 240, 241, 246, 255);
  float h = apoio ? txt_bloco(TXT_CAPTION2, apoio, 0, 0, 0, x, 0, larg, 26.0f, 0.0f, 2) : 0.0f;
  float y = yc - ((float)l.h + (apoio ? h + 4.0f : 0.0f)) * 0.5f;
  txt_desenhar_alpha(l, x, y, a);
  if (apoio) txt_bloco(TXT_CAPTION2, apoio, 166, 169, 180, x, y + (float)l.h + 4.0f, larg, 26.0f, a, 2);
}

// Two values side by side, the first on the left. Returns nothing; the chosen one is filled.
static void doisValores(int linha, float dir, float yc, const char *um, const char *dois, int primeiro, float a) {
  float w2 = chipLargura(dois), w1 = chipLargura(um), x2 = dir - w2, x1 = x2 - 14.0f - w1;
  int aqui = foco == linha;
  chip(x1, yc, um, primeiro, aqui && primeiro, 0, a);
  chip(x2, yc, dois, !primeiro, aqui && !primeiro, 0, a);
  ponteiro_alvo(x1, yc - CHIP_H * 0.5f, w1, CHIP_H, NULL, tocarForm, linha, linha != L_PIN);
  ponteiro_alvo(x2, yc - CHIP_H * 0.5f, w2, CHIP_H, NULL, tocarForm, linha, linha == L_PIN);
}

static void desenharForm(float a) {
  float w = 1080.0f, x = (NV_TELA_W - w) * 0.5f, esq = x + 54.0f, dir = x + w - 54.0f;
  float h = alvo ? 400.0f : 706.0f, y = alvo ? 330.0f : 236.0f, yc;
  int i;
  titulo(alvo ? "Editar perfil" : "Novo perfil", y - 112.0f, a);
  plrui_material((GfxRect){ x, y, w, h }, 40.0f, 1, a);

  yc = y + 86.0f;
  linhaRotulo(esq, yc, "Nome", NULL, 400.0f, a);
  { const char *s = f.nome[0] ? f.nome : "Digite um nome";
    TxtLinha l = txt_linha_corta(TXT_G23B, s, 240, 241, 246, 255, 560.0f);
    GfxRect c = { dir - (float)l.w - 64.0f, yc - CHIP_H * 0.5f, (float)l.w + 64.0f, CHIP_H };
    gfx_cor(c, 0.5f, 1, 1, 1, 0.10f * a);
    if (foco == L_NOME) gfx_anel_fora(c, 0.5f, 3.0f, 4.0f, 1, 1, 1, a);
    txt_desenhar_alpha(l, c.x + 32.0f, yc - (float)l.h * 0.5f, (f.nome[0] ? 1.0f : 0.6f) * a);
    ponteiro_alvo(c.x, c.y, c.w, c.h, NULL, tocarForm, L_NOME, 0); }

  yc += 98.0f;
  linhaRotulo(esq, yc, "Cor", NULL, 400.0f, a);
  for (i = 0; i < N_CORES; i++) {
    float d = 54.0f, cx = dir - d - (float)(N_CORES - 1 - i) * (d + 18.0f), r, g, b;
    GfxRect c = { cx, yc - d * 0.5f, d, d };
    corHex(CORES[i], &r, &g, &b);
    gfx_rect(c, 0, GFX_DISCO, 0, 0, 0, 0, r, g, b, a);
    if (f.cor == i) gfx_anel_fora(c, 0.5f, 3.0f, foco == L_COR ? 5.0f : 3.0f, 1, 1, 1, (foco == L_COR ? 1.0f : 0.55f) * a);
    ponteiro_alvo(cx - 8.0f, c.y - 8.0f, d + 16.0f, d + 16.0f, NULL, tocarForm, L_COR, i);
  }
  if (f.cor < 0 && foco == L_COR) {   // a colour from another app: shown apart until one of these is picked
    float r, g, b;
    GfxRect c = { dir - 6.0f * 72.0f - 12.0f, yc - 27.0f, 54.0f, 54.0f };
    corHex(f.corOriginal, &r, &g, &b);
    gfx_rect(c, 0, GFX_DISCO, 0, 0, 0, 0, r, g, b, a);
    gfx_anel_fora(c, 0.5f, 3.0f, 5.0f, 1, 1, 1, a);
  }

  if (!alvo) {
    yc += 114.0f;
    linhaRotulo(esq, yc, "Para quem é?", "Infantil: as cenas marcadas são puladas e os palavrões ficam sem som", 520.0f, a);
    doisValores(L_QUEM, dir, yc, "Infantil", "Adultos", f.infantil, a);
    yc += 114.0f;
    linhaRotulo(esq, yc, "Add-ons", "Usar os add-ons do perfil principal ou começar sem nenhum", 440.0f, a);
    doisValores(L_ADDONS, dir, yc, "Iguais aos do principal", "Nenhum", f.addons, a);
    yc += 108.0f;
    linhaRotulo(esq, yc, "PIN (senha)", "Pedido ao abrir este perfil", 480.0f, a);
    doisValores(L_PIN, dir, yc, "Sem PIN", "Criar um PIN", !f.pin, a);
  }
  yc = y + h - 82.0f;
  { const char *sim = alvo ? "Salvar" : "Criar";
    float w2 = chipLargura(sim), w1 = chipLargura("Cancelar"), x2 = dir - w2, x1 = x2 - 18.0f - w1;
    chip(x1, yc, "Cancelar", 0, foco == L_BOTOES && !botao, 0, a);
    chip(x2, yc, sim, 1, foco == L_BOTOES && botao, 0, a);
    ponteiro_alvo(x1, yc - 31.0f, w1, CHIP_H, NULL, tocarForm, L_BOTOES, 0);
    ponteiro_alvo(x2, yc - 31.0f, w2, CHIP_H, NULL, tocarForm, L_BOTOES, 1); }
}

static void desenharMenu(float a) {
  int L[8], n = menuLinhas(L), i;
  float w = 640.0f, lh = 80.0f, h = (float)n * lh + 48.0f, x = (NV_TELA_W - w) * 0.5f, y = 330.0f;
  titulo(alvoNome, y - 118.0f, a);
  plrui_material((GfxRect){ x, y, w, h }, 36.0f, 1, a);
  for (i = 0; i < n; i++) {
    GfxRect r = { x + 24.0f, y + 24.0f + (float)i * lh, w - 48.0f, lh };
    int c = i == foco, perigo = L[i] == M_APAGAR;
    TxtLinha l = c ? txt_linha_corta(TXT_BODY, menuTexto(L[i]), perigo ? 176 : 16, perigo ? 28 : 18, perigo ? 34 : 24, 255, r.w - 60.0f)
                   : txt_linha_corta(TXT_BODY, menuTexto(L[i]), perigo ? 240 : 240, perigo ? 128 : 241, perigo ? 130 : 246, 255, r.w - 60.0f);
    if (c) gfx_cor(r, 20.0f / r.h, 0.98f, 0.98f, 0.99f, a);
    txt_desenhar_alpha(l, r.x + 30.0f, r.y + (r.h - (float)l.h) * 0.5f, a);
    ponteiro_alvo(r.x, r.y, r.w, r.h, tocarLinha, tocarMenu, i, 0);
  }
  if (principalAlvo()) {
    TxtLinha l = txt_linha(TXT_CAPTION, "O perfil principal não pode ser excluído.", 166, 169, 180, 255);
    txt_desenhar_alpha(l, (NV_TELA_W - (float)l.w) * 0.5f, y + h + 30.0f, a);
  }
}

static void desenharConfirma(float a) {
  float w = 860.0f, h = 300.0f, x = (NV_TELA_W - w) * 0.5f, y = 370.0f, w1, w2, x1;
  char t[128];
  snprintf(t, sizeof t, i18n("Excluir %s?"), alvoNome);
  titulo(t, y - 118.0f, a);
  plrui_material((GfxRect){ x, y, w, h }, 36.0f, 1, a);
  txt_bloco(TXT_BODY, "O histórico, a lista e os ajustes deste perfil são apagados em todos os aparelhos. Não dá para desfazer.",
            214, 216, 224, x + 54.0f, y + 46.0f, w - 108.0f, 36.0f, a, 3);
  w1 = chipLargura("Cancelar"); w2 = chipLargura("Excluir perfil");
  x1 = x + w - 54.0f - w2 - 18.0f - w1;
  chip(x1, y + h - 72.0f, "Cancelar", 0, foco == 0, 0, a);
  chip(x1 + w1 + 18.0f, y + h - 72.0f, "Excluir perfil", 1, foco == 1, 1, a);
  ponteiro_alvo(x1, y + h - 103.0f, w1, CHIP_H, NULL, tocarConfirma, 0, 0);
  ponteiro_alvo(x1 + w1 + 18.0f, y + h - 103.0f, w2, CHIP_H, NULL, tocarConfirma, 1, 0);
}

static void desenharErro(float a) {
  float w = 860.0f, h = 290.0f, x = (NV_TELA_W - w) * 0.5f, y = 370.0f, wb = chipLargura("OK");
  plrui_material((GfxRect){ x, y, w, h }, 36.0f, 1, a);
  txt_bloco(TXT_BODY, erroTexto ? erroTexto : "", 236, 237, 242, x + 54.0f, y + 50.0f, w - 108.0f, 36.0f, a, 3);
  chip(x + w - 54.0f - wb, y + h - 72.0f, "OK", 1, 1, 0, a);
  ponteiro_alvo(x + w - 54.0f - wb, y + h - 103.0f, wb, CHIP_H, NULL, tocarErro, 0, 0);
}

static void desenharOcupado(Uint32 agora, float a) {
  const char *s = feita.acao == T_CRIAR ? "Criando o perfil…" : feita.acao == T_APAGAR ? "Excluindo o perfil…" : "Salvando…";
  TxtLinha l = txt_linha(TXT_TITULO3, s, 240, 241, 246, 255);
  plrui_anel(NV_TELA_W * 0.5f, 480.0f, 84.0f, 0, agora, a);
  txt_desenhar_alpha(l, (NV_TELA_W - (float)l.w) * 0.5f, 560.0f, a);
}

void perfilgerir_desenhar(Uint32 agora) {
  if (anim > 0.004f && painel != P_FECHADO) {
    float a = anim;
    ponteiro_camada();
    ponteiro_alvo(0, 0, NV_TELA_W, NV_TELA_H, NULL, NULL, 0, 0);
    gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f, 0.02f, 0.025f, 0.035f, 0.965f * a);
    switch (painel) {
      case P_MENU: desenharMenu(a); break;
      case P_FORM: desenharForm(a); break;
      case P_CONFIRMA: desenharConfirma(a); break;
      case P_ERRO: desenharErro(a); break;
      case P_OCUPADO: desenharOcupado(agora, a); break;
    }
  }
  if (teclaPara) teclado_desenhar(agora);
}
