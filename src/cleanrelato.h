// NUVIO CLEAN LEGACY: O REGISTRO E AS QUEDAS VAO PARA O SERVIDOR DO DONO (pedido do dono,
// 17/12/2026). "Enviar registro", o envio automatico e o relato de queda da abertura seguinte
// iam para o servidor do projeto original (NV_REC_URL, que este build nem tem). Agora vao para
// o servidor do Nuvio Clean, POST <servidor>/api/reports {kind, text}: a caixa que a pagina de
// administracao e a conferencia noturna de quedas leem. O servidor guarda ate 20 000
// caracteres por relato (e tira os enderecos), entao vai o FIM do registro, onde o problema
// aparece, cortado no comeco de uma linha. Testado em tests/cleanrelato.sh.
#ifndef NV_CLEANRELATO_H
#define NV_CLEANRELATO_H
#include <stddef.h>

#define CLEANRELATO_MAX_TEXTO 19500

// <base>/api/reports; 0 sem servidor.
int cleanrelato_url(char *dst, size_t n, const char *base);
// O corpo JSON (malloc): kind "crash", "sync" ou "error" (outro vira "error"); o texto comeca
// com "Nuvio Clean Legacy <versao> (<plataforma>)" para separar do app Nuvio Clean. `cabeca`
// (pode ser NULL; ate 4000 bytes) vem logo depois e nunca e cortada: o resumo do alinhamento das
// cenas, que o fim do registro podia nao ter.
// Linhas curtas de diagnostico que vao no TOPO do relato (nunca cortadas), as ultimas 1500 bytes:
// o meio de um registro longo e cortado e a linha que importava sumia (capas do Discover).
void cleanrelato_anotar(const char *linha);
// Copia as anotacoes (texto com \n) para dst; bytes escritos.
int  cleanrelato_anotacoes(char *dst, size_t n);
char *cleanrelato_corpo(const char *kind, const char *versao, const char *plataforma,
                        const char *cabeca, const char *texto);

#endif
