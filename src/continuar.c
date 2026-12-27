#include "continuar.h"
#include "agenda.h"   // Nuvio Clean Legacy: a data do proximo episodio (TMDB)
#include "ajustes.h"
#include "idioma.h"
#include "layout.h"
#include "recomenda.h"
#include "badges.h"
#include "text.h"
#include "anim.h"
#include "revela.h"
#include "proximo.h"
#include "trakt.h"
#include "simkl.h"
#include "cwordem.h"
#include "descoberta.h"
#include "dados.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// A lista de episodios do card terminado. O catalogo so recebe episodios
// quando o titulo e ABERTO (app.c), entao o card do Continuar — uma copia sem
// lista — ficava para sempre no episodio que acabou. So o card TERMINADO pede
// (costuma ser um so), e no maximo uma vez a cada 30 s por titulo: sem meta a
// resposta volta vazia, e pedir a cada quadro so disputaria o fio com o
// detalhe.
//
// UM RELOGIO POR TITULO. Era um so ("ultimo"): com DOIS cards terminados na
// fileira eles se revezavam no "ultimo", o limite de 30 s nunca valia e os
// dois pediam de novo a cada resposta — 47 pedidos em ~7 min no registro
// 25007 (webOS 1.7.4, tt39304754 e tt33044444 alternando).
#define CW_PEDIDOS 8
static void pedirEpisodios(int idx, const char *imdb) {
  static struct { char imdb[64]; time_t quando; } ped[CW_PEDIDOS];
  time_t agora = time(NULL);
  int i, vaga = 0;
  desc_episodios_pendente();
  if (desc_episodios_carregando(idx)) return;
  for (i = 0; i < CW_PEDIDOS; i++) {
    if (!strcmp(ped[i].imdb, imdb)) {
      if (agora - ped[i].quando < 30) return;
      vaga = i;
      break;
    }
    if (ped[i].quando < ped[vaga].quando) vaga = i;   // o mais antigo cede a vaga
  }
  snprintf(ped[vaga].imdb, sizeof ped[vaga].imdb, "%s", imdb);
  ped[vaga].quando = agora;
  printf("[cw] %s terminado sem lista de episodios: pedindo para achar o proximo\n", imdb);
  desc_episodios(idx, 0);
}

// NUVIO CLEAN LEGACY: o proximo de um episodio terminado fica lembrado no disco (cwordem.h), e a abertura
// seguinte ja o mostra no primeiro quadro, sem esperar a lista de episodios.
#define CW_PROX_ARQ "cwproximo.txt"
void continuar_lembrados_carregar(void) {
  char *t = dados_ler(CW_PROX_ARQ);
  if (t) cwo_prox_ler(t);
  free(t);
}
static void *fioGravarLembrados(void *u) {
  static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
  size_t cap = CWO_FILEIRA_MAX * 260 + 1;
  char *t = malloc(cap);
  (void)u;
  pthread_mutex_lock(&trava);   // o texto e tirado ja com a vez: o ultimo a gravar grava o mais novo
  if (t && cwo_prox_texto(t, cap) > 0) dados_gravar_leve(CW_PROX_ARQ, t);
  pthread_mutex_unlock(&trava);
  free(t);
  return NULL;
}
static void idTerminado(const CatItem *c, char *dst, size_t cap) {
  int L = (int)strcspn(c->imdb, ":");
  snprintf(dst, cap, "%.*s:%d:%d", L, c->imdb, c->temporada, c->episodio);
}
static void lembrarProximo(const CatItem *c, int t, int e, const char *nome, long long estreiaMs) {
  char id[64];
  pthread_t f;
  idTerminado(c, id, sizeof id);
  if (cwo_prox_lembrar(id, t, e, nome, estreiaMs) && !pthread_create(&f, NULL, fioGravarLembrados, NULL)) pthread_detach(f);
}
static int proximoLembrado(const CatItem *c, ProxSugestao *saida, int *futuro) {
  char id[64];
  CwoProx p;
  if (!c || strcmp(c->tipo, "series")) return 0;
  idTerminado(c, id, sizeof id);
  if (!cwo_prox(id, &p)) return 0;
  memset(saida, 0, sizeof *saida);
  saida->temporada = p.temporada; saida->episodio = p.episodio;
  snprintf(saida->nome, sizeof saida->nome, "%s", p.nome);
  if (futuro) *futuro = p.estreiaMs != CWO_SEM_DATA && p.estreiaMs > (long long)time(NULL) * 1000LL;
  return 1;
}

void continuar_desenhar(const CatItem *ci, GfxRect r, float raio) {
  CatItem copia;
  ProxSugestao prox;
  int idx, trocado = 0, semProx = 0, futuro = 0, emBreve = 0;
  if (!ci) return;
  // Episodio ja terminado (ajuste Percentual assistido): o card passa a
  // anunciar o PROXIMO (prox_seguinte, proximo.h). A decisao mora aqui, e nao
  // na home, porque so muda o que este card ESCREVE — nenhuma fileira nova,
  // nenhum poster a mais para decodificar.
  //
  // A copia COM episodios, quando ha (cat_indice_titulo): a do card costuma
  // nao ter lista, e a do detalhe aberto antes tem.
  // NUVIO CLEAN LEGACY: a pessoa viu o ultimo episodio e nada foi anunciado (descoberta.c decidiu): so a
  // serie. "Nova temporada sem data"; no dia em que saiu um episodio que nao e o final, "Em breve".
  if (cwo_fim(ci->imdb)) {
    AgItem ag;
    char base[24];
    snprintf(base, sizeof base, "%s", ci->imdb);
    { char *c = strchr(base, ':'); if (c) *c = 0; }
    emBreve = agenda_registro_em(base, &ag) && ag.dataProx[0] && strcmp(ag.tipoEp, "finale");
    copia = *ci;
    copia.restanteMin = copia.progresso = copia.episodio = 0;
    copia.nomeEpisodio[0] = 0;
    ci = &copia;
    trocado = semProx = 1;
  }
  idx = cat_indice_titulo(ci->imdb, cat_indice_por_imdb(ci->imdb));
  if (idx >= 0 && !strcmp(ci->tipo, "series") && ci->temporada > 0 &&
      ci->episodio > 0 && ci->progresso >= ajustes_cw_concluido()) {
    if (cat_n_episodios(idx) <= 0) {
      pedirEpisodios(idx, ci->imdb);
      // A lista ainda nao chegou: o proximo da ultima vez. Sem ele, so a serie; o episodio visto nunca.
      copia = *ci;
      copia.restanteMin = copia.progresso = copia.episodio = 0;
      copia.nomeEpisodio[0] = 0;
      if (proximoLembrado(ci, &prox, &futuro)) {
        copia.temporada = prox.temporada;
        copia.episodio = prox.episodio;
        snprintf(copia.nomeEpisodio, sizeof copia.nomeEpisodio, "%s", prox.nome);
      } else {
        AgItem ag;
        char base[24];
        snprintf(base, sizeof base, "%.*s", (int)strcspn(ci->imdb, ":"), ci->imdb);
        semProx = agenda_registro_em(base, &ag) && !ag.dataProx[0] && ag.ultT > 0 && ag.dataUlt[0] &&
                  agenda_dias(ag.dataUlt) < 0 && !agenda_ja_saiu(&ag, ci->temporada, ci->episodio + 1);
      }
      ci = &copia;
      trocado = 1;
    } else if (prox_seguinte_anunciado(ci, cat_episodio(idx, 0), cat_n_episodios(idx),
                                     ajustes_cw_concluido(),
                                     (long long)time(NULL) * 1000LL, &prox, &futuro)) {
      long long ms = PROX_SEM_DATA;   // o mesmo valor de CWO_SEM_DATA
      int k, nk = cat_n_episodios(idx);
      for (k = 0; k < nk; k++) {
        const CatEp *ep = cat_episodio(idx, k);
        if (ep && ep->temporada == prox.temporada && ep->episodio == prox.episodio) { ms = prox_episodio_data_ms(ep); break; }
      }
      lembrarProximo(ci, prox.temporada, prox.episodio, prox.nome, ms);
      copia = *ci;
      copia.temporada = prox.temporada;
      copia.episodio  = prox.episodio;
      snprintf(copia.nomeEpisodio, sizeof copia.nomeEpisodio, "%s", prox.nome);
      // O selo de "restam N min" e da duracao do episodio ANTERIOR e a barra e
      // do progresso dele; nenhum dos dois descreve um episodio que nao comecou.
      copia.restanteMin = 0;
      copia.progresso = 0;
      ci = &copia;
      trocado = 1;
    } else {
      // NUVIO CLEAN LEGACY: A LISTA ACABOU NO EPISODIO VISTO (o dono, 21/12/2026: o visto nao fica no
      // Continuar, o proximo sim). A Agenda (TMDB) sabe do proximo ja anunciado: esse. Nada anunciado:
      // o cartao fica so com a serie e "Nova temporada sem data", sem o episodio visto.
      AgItem ag;
      char base[24];
      snprintf(base, sizeof base, "%s", ci->imdb);
      { char *c = strchr(base, ':'); if (c) *c = 0; }
      if (agenda_registro_em(base, &ag)) {
        int dp = ag.dataProx[0] ? agenda_dias(ag.dataProx) : AG_SEM_DATA;
        // De amanha em diante: ninguem o viu ainda, mesmo marcado (a serie inteira marcada como vista)
        int depois = ag.temporada > ci->temporada ||
                     (ag.temporada == ci->temporada && ag.episodio > ci->episodio) ||
                     (dp != AG_SEM_DATA && dp > 0);
        copia = *ci;
        copia.restanteMin = 0;
        copia.progresso = 0;
        if (ag.dataProx[0] && depois) {
          lembrarProximo(ci, ag.temporada, ag.episodio, ag.nomeEp,
                         dp == AG_SEM_DATA ? CWO_SEM_DATA : ((long long)time(NULL) / 86400LL + dp) * 86400000LL);
          copia.temporada = ag.temporada;
          copia.episodio  = ag.episodio;
          snprintf(copia.nomeEpisodio, sizeof copia.nomeEpisodio, "%s", ag.nomeEp);
          ci = &copia;
          trocado = futuro = 1;
        } else if (!ag.dataProx[0] && ag.dataUlt[0] && agenda_dias(ag.dataUlt) < 0) {
          copia.episodio = 0;              // sem a linha do episodio visto
          copia.nomeEpisodio[0] = 0;
          // Ha episodios ja exibidos depois do visto e a lista ainda nao os trouxe: "A seguir", sem numero
          semProx = !(ag.ultT > 0 && agenda_ja_saiu(&ag, ci->temporada, ci->episodio + 1));
          ci = &copia;
          trocado = 1;
        }
      }
    }
  }

  {
  float esc = r.w / NV_DESTAQUE_W;
  float pad = NV_CW_PAD * esc, largura = r.w - pad * 2;
  // Veu so na base (gfx.h, gfx_veu_base): o nome e o episodio ficam embaixo;
  // o selo de cima tem o proprio fundo.
  //
  // O RAIO E O DA ARTE (#144). Era NV_RAIO_CARD fixo (~13 px neste cartao),
  // enquanto a arte usa o raio de Ajustes: com raio maior os cantos do veu
  // passavam por fora da curva da arte e apareciam como cantos escuros e
  // "cortados" na base do cartao.
  gfx_veu_base(r, raio, NV_CW_VEU_F, NV_CW_VEU_A);

  // Um retangulo compacto, nao uma pilula. Nunca inventar status de estreia.
  if (ci->restanteMin > 0 || trocado || (ci->progresso == 0 && (trakt_e_a_seguir(ci->imdb) || simkl_e_a_seguir(ci->imdb) || cwo_cartao_a_seguir(ci->imdb)))) {
    char selo[48];
    int h = ci->restanteMin / 60, m = ci->restanteMin % 60;
    // "A SEGUIR" e nao "53min Restantes": o item de progresso 0 e o proximo
    // episodio de uma serie cujo ultimo terminou (issue #66) — ninguem
    // comecou a ve-lo, entao "restantes" seria mentira.
    // O "a seguir" que AINDA NAO FOI AO AR (issue #127) diz quando estreia:
    // "A seguir" nele prometia um episodio que nao ha como tocar. Quem e
    // futuro e a decisao unica da montagem (cwo_e_futuro), a mesma que o poe
    // em "Proximos episodios".
    char quando[32];
    // NUVIO CLEAN LEGACY: a data que a Agenda ja tem do TMDB (o dono, 21/12/2026: series ainda nao
    // exibidas diziam "A seguir" porque o Cinemeta nao tinha a data do episodio, "sem data de estreia
    // (conta como exibido)"). Quando o episodio do cartao e o proximo da Agenda e a data e de hoje em
    // diante: "Estreia em 3 dias" / "amanha" / a data, como na Agenda.
    char quandoAg[64] = "";
    if (ci->progresso == 0) {
      char base[24]; int t = 0, e = 0;
      snprintf(base, sizeof base, "%s", ci->imdb);
      { char *c = strchr(base, ':'); if (c) { *c = 0; sscanf(c + 1, "%d:%d", &t, &e); } }
      if (ci->temporada > 0 && ci->episodio > 0) { t = ci->temporada; e = ci->episodio; }
      static AgItem agc; const AgItem *ag = agenda_registro_em(base, &agc) ? &agc : NULL;
      if (ag && ag->dataProx[0] && agenda_dias(ag->dataProx) >= 0 && agenda_dias(ag->dataProx) != AG_SEM_DATA &&
          (!t || (ag->temporada == t && ag->episodio == e)))
        agenda_quando(ag->dataProx, quandoAg, sizeof quandoAg);
      // Nada anunciado (a temporada acabou, a proxima sem data) e o Cinemeta tambem sem data: diz isso
      // (ela vai para o fim da fileira, descoberta.c), e nao "A seguir"
      else if (ag && !ag->dataProx[0] && ag->dataUlt[0] && agenda_dias(ag->dataUlt) < 0 &&
               cwo_estreia(ci->imdb) == CWO_SEM_DATA && !agenda_ja_saiu(ag, t, e)) {
        snprintf(quandoAg, sizeof quandoAg, "-");
        semProx = 1;   // o episodio do cartao e um palpite: sem a linha dele
      }
    }
    if (semProx) snprintf(quandoAg, sizeof quandoAg, "-");
    if (emBreve) snprintf(selo, sizeof selo, "%s", i18n("Em breve"));
    else if (!strcmp(quandoAg, "-")) snprintf(selo, sizeof selo, "%s", i18n("Nova temporada sem data"));
    else if (quandoAg[0]) snprintf(selo, sizeof selo, i18n("Estreia %s"), quandoAg);
    else if (ci->progresso == 0 && cwo_e_futuro(ci->imdb) &&
        cwo_data_curta(cwo_estreia(ci->imdb), (long long)time(NULL) * 1000LL,
                       ajustes_idioma(), 0, quando, sizeof quando))
      snprintf(selo, sizeof selo, i18n("Estreia %s"), quando);
    else if (ci->progresso == 0 && (trocado || trakt_e_a_seguir(ci->imdb) || simkl_e_a_seguir(ci->imdb) || cwo_cartao_a_seguir(ci->imdb)))
      snprintf(selo, sizeof selo, "%s", i18n(futuro ? "Em breve" : "A seguir"));
    else if (h && m) snprintf(selo, sizeof selo, i18n("%dh %dmin Restantes"), h, m);
    else if (h) snprintf(selo, sizeof selo, i18n("%dh Restantes"), h);
    else snprintf(selo, sizeof selo, i18n("%dmin Restantes"), m);
    float bw = badge_largura(selo);
    if (bw <= largura)
      badge_desenhar(r.x + r.w - pad - bw, r.y + pad, selo,
                     BADGE_NEUTRO, 1.0f);
  }

  // O selo do IMDb, no CANTO INFERIOR DIREITO (issue #87): o card ja tinha a
  // nota no CatItem — quem nao a lia era o enfeite do Trakt — e a fileira e o
  // unico lugar da home onde ela nao aparecia. O desenho e o mesmo selo da
  // aba Salvos (rec_selo_imdb), pela base da linha do titulo e com o mesmo
  // `pad` lateral do badge de "restam". A largura dele e medida ANTES do
  // texto e sai da pista das linhas, que encurtam em vez de passar por baixo.
  float seloLarg = 0.0f;
  if (ci->nota > 0 && ajustes_notas_home())
    seloLarg = badge_imdb_largura(ci->nota);
  // Quando o selo existe as linhas de texto perdem seloLarg + uma folga de
  // 16*esc — e o preco ja sai na largura, porque rec_selo_imdb ancora pela
  // esquerda e so devolve a medida depois de desenhar.
  float livre = largura - (seloLarg > 0 ? seloLarg + 16.0f * esc : 0.0f);
  if (livre < 40.0f) livre = 40.0f;   // texto sempre ganha um minimo de pista

  float base = r.y + r.h - 30*esc;
  int serie = !semProx && !strcmp(ci->tipo, "series") && ci->temporada > 0 && ci->episodio > 0;
  if (serie && ci->nomeEpisodio[0]) {
    TxtLinha ep = txt_linha_corta(TXT_CW_META, ci->nomeEpisodio, 230, 232, 238, 255, livre);
    base -= ep.h;
    txt_desenhar_alpha(ep, r.x + pad, base, 1);
    base -= 4*esc;
  }
  if (seloLarg > 0)
    badge_imdb(r.x + r.w - pad - seloLarg, base - BADGE_H, ci->nota, 0, 1.0f);
  TxtLinha titulo = txt_linha_corta(TXT_CW_TITULO, ci->titulo, 247, 248, 250, 255, livre);
  base -= titulo.h;
  txt_desenhar_alpha(titulo, r.x + pad, base, 1);
  if (serie) {
    // Sem sigla "T1:E2": quem ve o card nao sabe o que T e E querem dizer.
    // Sao duas chaves prontas da tabela ("Temporada %d", "Episodio %d")
    // compostas aqui — em ingles sai "Season 1 · Episode 2".
    char tmpT[24], tmpE[24], te[64];
    snprintf(tmpT, sizeof tmpT, i18n("Temporada %d"), ci->temporada);
    snprintf(tmpE, sizeof tmpE, i18n("Episódio %d"), ci->episodio);
    snprintf(te, sizeof te, "%s · %s", tmpT, tmpE);
    TxtLinha ep = txt_linha(TXT_CW_META, te, 230, 232, 238, 255);
    txt_desenhar_alpha(ep, r.x + pad, base - ep.h - 4*esc, 1);
  }

  // Linha fina, recuada da moldura. A parte vazia nao vira uma faixa cinza.
  // A barra ANDA do valor que mostrava ate o novo (revela.h): na volta do
  // player o card cresce ate onde a pessoa parou, em vez de saltar.
  // O zero tambem e registrado: o "a seguir" que comeca a ser visto cresce
  // do nada ate o valor novo.
  float prog = revela_progresso(ci->imdb, ci->temporada, ci->episodio,
                                (float)ci->progresso, SDL_GetTicks());
  if (ci->progresso > 0) {
    float h = NV_CW_BAR_H * esc;
    float preenchido = largura * anim_clamp(prog / 100.f, 0, 1);
    if (preenchido < h) preenchido = h;
    GfxRect barra = {r.x + pad, r.y + r.h - NV_CW_BAR_BOTTOM*esc - h, preenchido, h};
    gfx_cor(barra, .5f, .96f, .965f, .98f, .98f);
  }
  }
}
