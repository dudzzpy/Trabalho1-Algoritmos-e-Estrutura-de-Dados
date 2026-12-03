#ifndef EXPERIMENTOS_BMAIS_H
#define EXPERIMENTOS_BMAIS_H
#include "bmais_produtos.h"

/* Cria a arvore medindo o tempo (ms) e mostra o resultado. 0 ok. */
int  bmais_criar_cronometrado(ArvoreBMais *a, TabelaProdutos *t, ModoCargaBMais modo, double *ms);
/* Mesma consulta pelo indice parcial (arquivo) e pela arvore B+ (memoria); media de varias execucoes. */
void bmais_comparar_produto(ArvoreBMais *a, TabelaProdutos *t, int64_t id);
/* Remocao, inclusao e inclusao com reorganizacao em COPIA dos dados (os originais nao sao alterados). 0 = validou. */
int  bmais_experimento_alteracoes(TabelaProdutos *original);
#endif
