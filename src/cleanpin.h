// NUVIO CLEAN LEGACY: A RODA DO PIN (o desenho do dono, look A; porte do PIN de
// ProfileSelectionScreen.kt do Nuvio Clean). Atras dela fica o fundo de cartazes que a escolha
// de perfil do legacy ja tem (psestilos.h), como o dono lembrou. As teclas
// sao de cleanpinregras.c (testado); aqui so o desenho e os posteres.
#ifndef NV_CLEANPIN_H
#define NV_CLEANPIN_H
#include "gfx.h"
#include "cleanpinregras.h"

// As caixas do codigo: linhas brancas e pontos (nunca os numeros). `tremor` em px.
void cleanpin_caixas_desenhar(int n, float cx, float y, float tremor, float alfa);
// A roda: uma linha (1 2 3 / 4 5 6 / 7 8 9, com o 0 embaixo do 7 8 9) num disco de vidro.
// `alvo` (toque): chamado com uma tecla CP_* quando um numero ou seta e tocado.
void cleanpin_dial_desenhar(const CpDial *d, float cx, float cy, float alfa,
                            void (*alvo)(int tecla, int b), int b);

// NUVIO CLEAN LEGACY: how the wheel works (the owner, December 2026: "if a user tries to make it then show him how
// to use the wheel"). Each key with the number it enters on the row being shown. `x` = left edge, `cy` = the wheel's.
void cleanpin_guia_desenhar(const CpDial *d, float x, float cy, float alfa);
#endif
