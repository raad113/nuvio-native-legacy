// Nuvio Clean Legacy: adding, editing and deleting a profile, the kids' mark and its PIN, with the real screen and
// remote keys against a made-up account. Also captures.   bash tests/perfilgerir_shot.sh <dir>
#define _GNU_SOURCE
#include "ajustes.h"
#include "cleanpinregras.h"
#include "dados.h"
#include "gfx.h"
#include "js.h"
#include "perfilgerir.h"
#include "perfilinfantil.h"
#include "perfilsel.h"
#include "perfis.h"
#include "teclado.h"
#include "tex_cache.h"
#include "text.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_opengles2.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static GLuint fbo, fboTex;
static int LW = 1920, LH = 1080;
static const char *saida;
static unsigned char rgba[1920 * 1080 * 4];
static void salvar(const char *id) {
  SDL_Surface *s = SDL_CreateRGBSurface(0, LW, LH, 24, 0xff, 0xff00, 0xff0000, 0);
  char nome[700];
  int x, y;
  glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, LW, LH, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  for (y = 0; y < LH; y++) for (x = 0; x < LW; x++)
    memcpy((unsigned char *)s->pixels + y * s->pitch + x * 3, rgba + ((size_t)(LH - 1 - y) * LW + x) * 4, 3);
  snprintf(nome, sizeof nome, "%s/%s.bmp", saida, id);
  assert(SDL_SaveBMP(s, nome) == 0);
  SDL_FreeSurface(s);
}

// --- The made-up account ----------------------------------------------------------------
static struct { int ha; char nome[64], cor[10], pin[8]; int addons; } C[7];
static int semRede, limpezas[7];
static char *conta(void) {
  char *b = malloc(8192); int i, k = 0, v = 0;
  k += sprintf(b, "[");
  for (i = 1; i < 7; i++) if (C[i].ha)
    k += sprintf(b + k, "%s{\"id\":\"u%d\",\"profile_index\":%d,\"name\":\"%s\",\"avatar_color_hex\":\"%s\",\"uses_primary_addons\":%s,\"uses_primary_plugins\":false,\"avatar_id\":null,\"avatar_url\":null}",
                 v++ ? "," : "", i, i, C[i].nome, C[i].cor, C[i].addons ? "true" : "false");
  strcpy(b + k, "]");
  return b;
}
char *falsa_rpc(const char *f, const char *corpo, int *st) {
  const char *p; char v[64];
  int id;
  if (st) *st = semRede ? 0 : 200;
  if (semRede) return NULL;
  id = (int)js_num(corpo, corpo + strlen(corpo), "p_profile_id", 0);
  if (!strcmp(f, "sync_pull_profiles")) return conta();
  if (!strcmp(f, "get_sync_owner")) return strdup("\"dono\"");
  if (!strcmp(f, "sync_pull_profile_locks")) {
    char *b = malloc(1024); int i, k = sprintf(b, "["), n = 0;
    for (i = 1; i < 7; i++) if (C[i].ha) k += sprintf(b + k, "%s{\"profile_id\":%d,\"pin_enabled\":%s}", n++ ? "," : "", i, C[i].pin[0] ? "true" : "false");
    strcpy(b + k, "]"); return b;
  }
  if (!strcmp(f, "sync_push_profiles")) {
    int i, tem[7] = { 0 };
    SDL_Delay(350);
    p = js_array(corpo, corpo + strlen(corpo), "p_profiles"); assert(p);
    for (; p; p = js_prox(js_fim(p))) {
      const char *q = js_fim(p);
      i = (int)js_num(p, q, "profile_index", 0); assert(i > 0 && i < 7);
      tem[i] = C[i].ha = 1;
      js_texto(p, q, "name", C[i].nome, sizeof C[i].nome);
      js_texto(p, q, "avatar_color_hex", C[i].cor, sizeof C[i].cor);
      C[i].addons = js_bruto(p, q, "uses_primary_addons", v, sizeof v) && !strcmp(v, "true");
    }
    for (i = 1; i < 7; i++) if (!tem[i]) memset(&C[i], 0, sizeof C[i]);
    return strdup("");
  }
  if (!strcmp(f, "sync_delete_profile_data")) { limpezas[id]++; return strdup(""); }
  if (!strcmp(f, "set_profile_pin")) { js_texto(corpo, corpo + strlen(corpo), "p_pin", C[id].pin, sizeof C[id].pin); return strdup(""); }
  js_texto(corpo, corpo + strlen(corpo), !strcmp(f, "clear_profile_pin") ? "p_current_pin" : "p_pin", v, sizeof v);
  if (!strcmp(f, "clear_profile_pin")) { if (strcmp(v, C[id].pin)) { *st = 400; return strdup("{\"message\":\"Invalid PIN\"}"); } C[id].pin[0] = 0; return strdup(""); }
  if (!strcmp(f, "verify_profile_pin")) return strdup(!strcmp(v, C[id].pin) ? "[{\"unlocked\":true}]" : "[{\"unlocked\":false}]");
  *st = 404; return NULL;
}
char *falsa_nuvem(const char *f, const char *corpo, const char *b, int *st) { (void)b; return falsa_rpc(f, corpo, st); }
int falsa_identidade(char *u, size_t nu, char *j, size_t nj) { extern const char *sessao_usuario(void); snprintf(u, nu, "%s", sessao_usuario()); snprintf(j, nj, "t"); return 1; }

// --- The remote ----------------------------------------------------------------------------
static void quadros(int n) {
  while (n--) {
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(8);
    perfilsel_atualizar(1.f / 60, SDL_GetTicks() - 3);   // the frame began before its keys
    if (n > 1) { SDL_Delay(2); continue; }   // only the last ones are drawn: software GL is slow
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, LW, LH);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    perfilsel_desenhar(SDL_GetTicks());
    SDL_Delay(2);
  }
}
static void ev(int tipo, SDL_Keycode k, int rep) {
  SDL_Event e; memset(&e, 0, sizeof e); e.type = tipo; e.key.keysym.sym = k; e.key.repeat = rep; perfilsel_evento(&e);
}
static void t(SDL_Keycode k) { ev(SDL_KEYDOWN, k, 0); ev(SDL_KEYUP, k, 0); quadros(3); }
static void segurar(void) {
  int i;
  ev(SDL_KEYDOWN, SDLK_RETURN, 0);
  for (i = 0; i < 16; i++) { SDL_Delay(50); ev(SDL_KEYDOWN, SDLK_RETURN, i & 1); quadros(1); }   // some repeats look like new presses
  ev(SDL_KEYUP, SDLK_RETURN, 0); quadros(3);
}
static void esperar(void) { int i; for (i = 0; i < 300 && perfilgerir_aberto(); i++) quadros(5); assert(!perfilgerir_aberto()); quadros(30); }
extern void teclado_shot_escrever(const char *s), teclado_shot_pronto(void);
static void digitar(const char *s) { teclado_shot_escrever(s); quadros(20); }
// 1234: left, OK, right, then down and left. The wheel stays on its row.
static void pin1234(void) { t(SDLK_LEFT); t(SDLK_RETURN); t(SDLK_RIGHT); t(SDLK_DOWN); t(SDLK_LEFT); quadros(5); }
static int perfilTem(int i) { int k; for (k = 0; k < perfis_n(); k++) if (perfis_item(k)->indice == i) return 1; return 0; }
static int trancado(int i) { int k; for (k = 0; k < perfis_n(); k++) if (perfis_item(k)->indice == i) return perfis_item(k)->temPin; return -1; }

int main(int argc, char **argv) {
  saida = argc > 1 ? argv[1] : "/tmp";
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_Window *w = SDL_CreateWindow("Nuvio: profiles", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN); assert(w);
  SDL_GLContext gl = SDL_GL_CreateContext(w); assert(gl); SDL_GL_SetSwapInterval(0);
  glGenTextures(1, &fboTex); glBindTexture(GL_TEXTURE_2D, fboTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, LW, LH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTex, 0);
  glViewport(0, 0, LW, LH); gfx_tamanho_alvo(LW, LH); assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1)); tex_iniciar(64);
  gfx_icones_dir("deploy/app/art");
  dados_iniciar(getenv("NUVIO_DADOS"));
  { char l[600]; snprintf(l, sizeof l, "%s/ajustes.txt", getenv("NUVIO_DADOS"));
    FILE *a = fopen(l, "w"); assert(a); fprintf(a, "idioma %s\n", argc > 2 ? argv[2] : "1"); fclose(a); }
  ajustes_dir(getenv("NUVIO_DADOS")); ajustes_iniciar();

  C[1].ha = 1; strcpy(C[1].nome, "Raad"); strcpy(C[1].cor, "#1E88E5");
  C[2].ha = 1; strcpy(C[2].nome, "Sara"); strcpy(C[2].cor, "#8E5BD0"); C[2].addons = 1;
  assert(dados_gravar("progresso-teste-p3.txt", "old") && dados_gravar("progresso-teste-p31.txt", "other"));
  assert(perfis_puxar() == 2);
  perfilsel_iniciar(); perfilsel_manter(); quadros(40);
  salvar("1-choose");

  // A new profile: the "+", the name, a colour, kids, its own add-ons, with a PIN
  t(SDLK_RIGHT); t(SDLK_RIGHT); quadros(30); salvar("2-plus");
  t(SDLK_RETURN); quadros(30); assert(perfilgerir_aberto());
  t(SDLK_RETURN); assert(teclado_aberto()); digitar("Lina"); salvar("3-keyboard");
  teclado_shot_pronto(); quadros(5);
  assert(!teclado_aberto());
  t(SDLK_DOWN); quadros(30); salvar("4-new-profile");
  t(SDLK_DOWN); t(SDLK_RIGHT); t(SDLK_DOWN); t(SDLK_RIGHT); quadros(10); salvar("5-new-profile-pin");
  t(SDLK_DOWN); t(SDLK_RETURN); quadros(12); salvar("6-adding");
  { int i; for (i = 0; i < 300 && perfis_n() < 3; i++) quadros(5); }
  quadros(60); assert(C[3].ha && !strcmp(C[3].nome, "Lina") && !C[3].addons && limpezas[3] == 1);
  assert(perfilTem(3)); assert(perfil_infantil(3)); assert(!dados_ler("progresso-teste-p3.txt") && dados_ler("progresso-teste-p31.txt"));
  puts("ok  a kids' profile is made, on a clean number");
  salvar("7-choose-pin");
  t(SDLK_DOWN); quadros(20); t(SDLK_DOWN); quadros(20); salvar("8-choose-pin-789"); t(SDLK_UP); t(SDLK_UP);
  pin1234(); quadros(30); salvar("9-pin-again");
  t(SDLK_UP); t(SDLK_LEFT); t(SDLK_LEFT); t(SDLK_LEFT); t(SDLK_LEFT); quadros(5); salvar("10-dont-match"); assert(!C[3].pin[0]);
  t(SDLK_UP); pin1234(); t(SDLK_UP); pin1234(); esperar(); quadros(20);
  assert(!strcmp(C[3].pin, "1234") && trancado(3) == 1);
  puts("ok  its PIN: typed twice, a different second one starts over");
  salvar("11-choose-after");

  // A short press on the profile with a PIN: the wheel; wrong = the guide comes up
  t(SDLK_RETURN); quadros(20); t(SDLK_LEFT); t(SDLK_LEFT); t(SDLK_LEFT); t(SDLK_LEFT);
  { int i; for (i = 0; i < 60; i++) quadros(1); } salvar("12-wrong-pin"); assert(!perfilsel_concluido());
  t(SDLK_ESCAPE); quadros(30); assert(!perfilsel_concluido());

  // Hold: the menu. Remove the PIN (it asks for it), then to an adults' profile, edit, delete
  segurar(); assert(perfilgerir_aberto()); quadros(30); salvar("13-menu");
  t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_RETURN); quadros(5); pin1234(); quadros(5); esperar();
  assert(!C[3].pin[0] && trancado(3) == 0);
  puts("ok  removing the PIN asks for it");
  segurar(); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_RETURN); esperar(); assert(!perfil_infantil(3));
  segurar(); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_RETURN); esperar(); assert(perfil_infantil(3));
  puts("ok  kids <-> adults");
  segurar(); t(SDLK_DOWN); t(SDLK_RETURN); quadros(20); t(SDLK_DOWN); t(SDLK_RIGHT); quadros(10); salvar("14-edit");
  t(SDLK_DOWN); t(SDLK_RETURN); esperar(); assert(strcmp(C[3].cor, "#E8963A") && C[3].ha && !strcmp(C[3].nome, "Lina"));
  puts("ok  the colour is changed");

  // The account can't be reached: nothing changes, and it says so
  semRede = 1;
  segurar(); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_RETURN); quadros(30); salvar("15-delete");
  t(SDLK_RIGHT); t(SDLK_RETURN);
  { int i; Uint32 ate = SDL_GetTicks() + 2600u; for (i = 0; SDL_GetTicks() < ate; i++) quadros(5); } salvar("16-no-connection"); assert(C[3].ha && perfilTem(3));
  t(SDLK_RETURN); esperar(); semRede = 0;
  // The main profile's PIN is asked first
  strcpy(C[1].pin, "1234"); assert(perfis_puxar() == 3); quadros(5);
  segurar(); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_DOWN); t(SDLK_RETURN); quadros(30); salvar("17-main-pin");
  pin1234(); quadros(60); t(SDLK_RIGHT); t(SDLK_RETURN); esperar();
  assert(!C[3].ha && !perfilTem(3) && !perfil_infantil(3) && limpezas[3] == 2 && C[1].ha && C[2].ha);
  puts("ok  deleting asks for the main profile's PIN and clears its data");
  salvar("18-deleted");
  segurar(); quadros(30); salvar("19-main-menu"); t(SDLK_ESCAPE); esperar();

  // A tap still opens
  t(SDLK_RIGHT); t(SDLK_RETURN); quadros(5); assert(perfilsel_concluido() && perfis_ativo() == 2);
  puts("ok  a short press opens the profile");
  return 0;
}
