#include "catalogo.h"
#include "descoberta.h"
#include "cwordem.h"
#include "perfis.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
int main(void){ static CatItem v[3], o[40]; static CatContExtra ex[3], ox[40]; long long amanha=((long long)time(0)+86400)*1000;
 const char *ids[3]={"tt1:1:2","tt2","tt26598805:1:10"};
 for(int i=0;i<3;i++){ snprintf(v[i].imdb,sizeof v[i].imdb,"%s",ids[i]); snprintf(v[i].titulo,sizeof v[i].titulo,"T%d",i); snprintf(v[i].tipo,sizeof v[i].tipo,i==1?"movie":"series"); ex[i].estreiaMs=CWO_SEM_DATA; }
 v[1].progresso=40; ex[0].aSeguir=ex[2].aSeguir=1; ex[2].futuro=1; ex[2].estreiaMs=amanha;
 assert(cat_ler_continuar(o,ox,40)==-1);
 uint64_t s=perfis_sessao_geracao();
 assert(cat_gravar_continuar(v,ex,3,s)); assert(!cat_gravar_continuar(v,ex,3,s+99));
 assert(cat_ler_continuar(o,ox,40)==3 && !memcmp(o,v,sizeof v) && !memcmp(ox,ex,sizeof ex));
 assert(cat_ler_continuar(o,ox,2)==-1);
 // an old whole-Home row is replaced by the saved one, in order
 static CatItem velho[4]; static CatFileira f[2]; memset(velho,0,sizeof velho);
 for(int i=0;i<4;i++) snprintf(velho[i].imdb,sizeof velho[i].imdb,"tt9%d",i);
 snprintf(f[0].chave,sizeof f[0].chave,"continue_watching"); f[0].n=2; snprintf(f[1].chave,sizeof f[1].chave,"outra"); f[1].ini=2; f[1].n=2;
 cat_definir_tudo(velho,4,f,2);
 assert(desc_restaurar_continuar()==3);
 int n=cat_copiar_fileira("continue_watching",o,40,NULL); assert(n==3); for(int i=0;i<3;i++) assert(!strcmp(o[i].imdb,ids[i]));
 assert(cat_copiar_fileira("outra",o,40,NULL)==2 && !strcmp(o[0].imdb,"tt92"));
 assert(cwo_e_futuro(ids[2])&&!cwo_e_futuro(ids[0])&&cwo_estreia(ids[2])==amanha&&cwo_cartao_a_seguir(ids[0])&&!cwo_cartao_a_seguir(ids[1]));
 // removing a card is remembered
 assert(desc_tirar_continuar("tt2",0,0)==1); struct timespec t={0,400000000}; nanosleep(&t,0);
 assert(cat_ler_continuar(o,ox,40)==2 && !strcmp(o[1].imdb,ids[2]) && ox[1].futuro && ox[1].aSeguir);
 cat_apagar_cache(); assert(cat_ler_continuar(o,ox,40)==-1);
 puts("continuar_salvo: ok"); return 0; }
