#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char *g; int dados_gravar(const char*n,const char*c){free(g);g=strdup(c);return 1;} char*dados_ler(const char*n){return g?strdup(g):NULL;}