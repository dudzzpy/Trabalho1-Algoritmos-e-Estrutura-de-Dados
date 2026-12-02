#ifndef EXPERIMENTOS_HASH_H
#define EXPERIMENTOS_HASH_H
#include "hash_acessos.h"
int hash_criar_cronometrado(HashAcessos *h, TabelaAcessos *t, double *ms);
void hash_comparar_usuario(HashAcessos *h, TabelaAcessos *t, int64_t id);
void hash_experimento_alteracoes(TabelaAcessos *t);
#endif
