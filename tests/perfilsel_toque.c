// Selecionar perfil por toque usa a mesma regra de PIN do controle remoto.
#include <assert.h>
#include <unistd.h>
#include "../src/perfilsel.c"
#include "../src/cleanpinregras.c"   // Nuvio Clean Legacy: the PIN wheel rules
// The wheel is drawn by cleanpin.c; this test only presses keys
void cleanpin_caixas_desenhar(int n, float cx, float y, float t, float a) { (void)n; (void)cx; (void)y; (void)t; (void)a; }
void cleanpin_dial_desenhar(const CpDial *d, float cx, float cy, float a, void (*alvo)(int, int), int b) { (void)d; (void)cx; (void)cy; (void)a; (void)alvo; (void)b; }

void cleanpin_guia_desenhar(const CpDial *d, float x, float cy, float a) { (void)d; (void)x; (void)cy; (void)a; }
// Nuvio Clean Legacy: the managing part isn't in this test
int perfilgerir_pode_criar(void) { return 0; }
int perfilgerir_aberto(void) { return 0; }
void perfilgerir_iniciar(void) {}
void perfilgerir_novo(void) {}
void perfilgerir_menu(int indice) { (void)indice; }
int ponteiro_ok_longo(void) { return 0; }
void perfilgerir_pin_resposta(int ok, const char *pin) { (void)ok; (void)pin; }
// A touch puts the focus on the profile and sends OK (ponteiro.h), which acts when it's let go
static void perfilAtivar(int slot, int indice);

static ContaPerfil ps[2] = {{.indice = 1}, {.indice = 2, .temPin = 1}};
static int selecionado = 1, total = 2;
const ContaPerfil *perfis_item(int i) { return i >= 0 && i < total ? &ps[i] : NULL; }
int perfis_n(void) { return total; }
PerfilAcao perfis_acao(int i) { return ps[i].temPin ? PERFIL_ACAO_PIN : PERFIL_ACAO_ENTRAR; }
void perfis_definir_ativo(int i) { selecionado = i; }
static char pinVisto[16]; static _Atomic int verificacoes;
int perfis_verificar_pin(int i, const char *p) {
  (void)i; snprintf(pinVisto, sizeof pinVisto, "%s", p); atomic_fetch_add(&verificacoes, 1); return 0;
}
SyncEstado sync_estado(void) { return SYNC_FALHOU; }
static void perfilAtivar(int slot, int indice) {
  SDL_Event e; memset(&e, 0, sizeof e);
  if (pinDe >= 0) return;   // the wheel covers the profiles
  perfilFocar(slot, indice);
  if (foco != slot || perfis_item(slot)->indice != indice) return;
  e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN; perfilsel_evento(&e);
  e.type = SDL_KEYUP; perfilsel_evento(&e);
}
int main(void) {
  foco = 0; pinDe = -1; preparando = verificando = concluido = 0;
  perfilFocar(1, 2); assert(foco == 1);
  perfilAtivar(1, 2); assert(pinDe == 1 && selecionado == 1 && !concluido);
  perfilAtivar(0, 1); assert(selecionado == 1 && pinDe == 1 && !concluido);
  // Nuvio Clean Legacy: the wheel. It starts on 1 2 3; OK = middle, Left/Right = sides.
  eventoPin(SDLK_LEFT); assert(!strcmp(pin, "1"));
  eventoPin(SDLK_DOWN); eventoPin(SDLK_DOWN); assert(pinLinha == 2);
  eventoPin(SDLK_DOWN); assert(!strcmp(pin, "10"));          // below 7 8 9: zero
  eventoPin(SDLK_ESCAPE); assert(!strcmp(pin, "1"));         // Back deletes one
  verificando = 1; pinTocar(CP_OK, 1); assert(!strcmp(pin, "1"));   // ignored while checking
  verificando = 0; pinTocar(CP_DIR, 1); assert(!strcmp(pin, "19"));  // a tap on the right number
  eventoPin(SDLK_ESCAPE); eventoPin(SDLK_ESCAPE); eventoPin(SDLK_ESCAPE); assert(pinDe == -1);

  // #289: no OK key; the 4th digit verifies by itself, number keys type.
  perfilAtivar(1, 2); assert(pinDe == 1 && pinLinha == 0);
  eventoPin(SDLK_1); eventoPin(SDLK_KP_2); eventoPin(SDLK_3);
  assert(!strcmp(pin, "123") && !verificando && atomic_load(&verificacoes) == 0);
  eventoPin(SDLK_BACKSPACE); assert(!strcmp(pin, "12"));
  eventoPin(SDLK_3);
  eventoPin(SDLK_DOWN); eventoPin(SDLK_DOWN); eventoPin(SDLK_DOWN);   // 4th digit from the wheel: 0
  assert(verificando);
  for (int i = 0; i < 2000 && !atomic_load(&resultadoPin); i++) usleep(1000);
  assert(atomic_load(&verificacoes) == 1 && !strcmp(pinVisto, "1230"));
  assert(atomic_load(&resultadoPin) == -1);   // stub says wrong
  eventoPin(SDLK_5); assert(strlen(pin) <= PS_PIN_LEN);  // ignored while checking
  verificando = 0; atomic_store(&resultadoPin, 0); pin[0] = 0;
  // Up stops at 1 2 3; the wheel stays on its row after a number
  eventoPin(SDLK_UP); eventoPin(SDLK_UP); eventoPin(SDLK_UP); assert(pinLinha == 0);
  eventoPin(SDLK_DOWN); eventoPin(SDLK_RETURN); assert(!strcmp(pin, "5") && pinLinha == 1);
  eventoPin(SDLK_ESCAPE); eventoPin(SDLK_ESCAPE); assert(pinDe == -1);
  // A right PIN: the PIN screen stays (boxes filled) while the profile's Home is prepared
  perfilAtivar(1, 2); eventoPin(SDLK_1); eventoPin(SDLK_2); eventoPin(SDLK_3); eventoPin(SDLK_4);
  assert(verificando);
  for (int i = 0; i < 2000 && !atomic_load(&resultadoPin); i++) usleep(1000);
  atomic_store(&resultadoPin, 0); verificando = 0;
  pinResultado(1, 1);
  assert(concluido && pinDe == 1 && strlen(pin) == 4);
  eventoPin(SDLK_ESCAPE); eventoPin(SDLK_1); assert(pinDe == 1 && strlen(pin) == 4);   // nothing changes it now
  pinDe = -1; memset(pin, 0, sizeof pin); pinAceito = 0; concluido = 0;
  puts("perfilsel #289 + wheel: 4th digit verifies, number keys, rows, zero, Back");
  preparando = 1; perfilAtivar(0, 1); assert(!concluido);
  preparando = 0; perfilAtivar(0, 2); assert(!concluido); // alvo antigo/identidade trocada
  perfilAtivar(0, 1); assert(concluido && selecionado == 1);
  repetir = 0; perfisRetentar(0, 0); assert(!repetir);
  total = 0; perfisRetentar(0, 0); assert(repetir);
  puts("perfilsel toque: PIN, bloqueio durante preparo, identidade e retentativa ok");
}
