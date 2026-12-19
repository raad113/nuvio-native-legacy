#ifndef ORDEMPADRAO_H
#define ORDEMPADRAO_H
// Nuvio Clean Legacy: the owner's row order as the default for TVs where
// nobody arranged the rows (no own order on the TV, none from the account).
// Only Nuvio Clean rows have a place in the list; every other row keeps its
// slot, and the Nuvio Clean rows are put in the owner's order inside the
// slots they already take.

// Place of a row key in the default order, or -1 if it has none.
int ordem_padrao_posto(const char *chave);

// Reorders `ordem` (n indexes into `chaves`) as described above.
void ordem_padrao_aplicar(const char *const *chaves, int *ordem, int n);

#endif
