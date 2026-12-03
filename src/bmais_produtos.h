/*
 * bmais_produtos.h - Arvore B+ EM MEMORIA sobre id_produto (chave de ordenacao de produtos.bin).
 *
 * Valor guardado na folha (endereco do registro):
 *     pos >= 0  registro n de produtos.bin
 *     pos <  0  registro (-pos - 1) de produtos.ovf   (area de overflow)
 *
 * Acompanha as operacoes da Parte 1:
 *   - inclusao: o produto vai para o overflow e a chave entra na arvore apontando para ele;
 *   - remocao: logica no arquivo (status 'R'); a chave sai da arvore (remocao preguicosa);
 *   - reorganizacao do arquivo (overflow cheio ou comando): todas as posicoes mudam e a
 *     arvore e reconstruida.
 * A arvore so existe em memoria; as estruturas devem comecar zeradas (ArvoreBMais a = {0};).
 */
#ifndef BMAIS_PRODUTOS_H
#define BMAIS_PRODUTOS_H

#include "arvore_bmais.h"
#include "tabela.h"

typedef enum { CARGA_POR_INSERCAO = 1, CARGA_ORDENADA = 2 } ModoCargaBMais;

static inline int64_t bmais_pos_overflow(long i) { return -(int64_t)i - 1; }

/* Constroi a arvore a partir de produtos.bin (e do overflow). Descarta a arvore anterior. 0 ok, -1 erro. */
int   bmais_produtos_criar(TabelaProdutos *t, ArvoreBMais *a, ModoCargaBMais modo);
/* Mesma convencao de tabela_buscar: NO_PRINCIPAL / NO_OVERFLOW / NAO_ENCONTRADO. Le so o registro apontado. */
Local bmais_produtos_buscar(TabelaProdutos *t, const ArvoreBMais *a, int64_t id, Produto *out, long *pos);
/* Retornos como tabela_inserir (0 ok, 1 ok e reorganizou, -1 duplicado, -2 invalido/erro) e tabela_remover (1/0).
   ns_arquivo / ns_indice (podem ser NULL): tempo gasto no arquivo e para atualizar a arvore. */
int   bmais_produtos_inserir(TabelaProdutos *t, ArvoreBMais *a, const Produto *p,
                             int64_t *ns_arquivo, int64_t *ns_indice);
int   bmais_produtos_remover(TabelaProdutos *t, ArvoreBMais *a, int64_t id,
                             int64_t *ns_arquivo, int64_t *ns_indice);
/* 1 se as duas arvores tem exatamente as mesmas chaves e enderecos. */
int   bmais_produtos_equivalentes(const ArvoreBMais *a, const ArvoreBMais *b);
/* Mostra o caminho da busca (raiz ate a folha) e o conteudo da folha que contem (ou conteria) a chave. */
void  bmais_produtos_mostrar_folha(const ArvoreBMais *a, int64_t chave);

#endif
