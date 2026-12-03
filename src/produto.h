/*
 * produto.h - Registro de produto (tamanho fixo, campos textuais) e E/S em disco.
 *
 * Layout de um registro em produtos.bin (54 bytes):
 *   id_produto (10) | marca (30) | categoria (1, CODIGO) | preco (11) | status (1) | '\n' (1)
 *
 *  - id_produto: numero com zeros a esquerda (ex.: 0000000123)  -> CHAVE UNICA
 *  - marca: texto preenchido com espacos a direita
 *  - categoria: COMPRESSAO POR DICIONARIO. O texto (ate 40 caracteres) e gravado como um codigo
 *    de 1 byte (0 = sem categoria; 1..255 = entrada de produtos.dic). Em memoria (struct Produto)
 *    a categoria continua sendo texto: a codificacao so acontece ao gravar/ler o registro.
 *    O formato anterior (sem compressao) tinha a categoria em texto de 40 bytes: 93 bytes/registro.
 *  - preco: "%011.2f" (ex.: 00001299.90)
 *  - status: 'A' = ativo, 'R' = removido (remocao logica / lapide)
 *
 * A posicao em bytes do registro n e n * TAM_REGISTRO. A leitura e sempre por
 * tamanho fixo (fread), nunca por linha.
 */
#ifndef PRODUTO_H
#define PRODUTO_H

#include <stdio.h>
#include <stdint.h>
#include "compressao.h"

#define TAM_ID        10
#define TAM_MARCA     30
#define TAM_CATEGORIA 40          /* tamanho maximo do TEXTO da categoria (em memoria) */
#define TAM_CATEGORIA_COD 1       /* tamanho do codigo gravado em disco */
#define TAM_PRECO     11
#define TAM_STATUS    1
#define TAM_REGISTRO  (TAM_ID + TAM_MARCA + TAM_CATEGORIA_COD + TAM_PRECO + TAM_STATUS + 1)
#define TAM_REGISTRO_LEGADO 93    /* formato antigo, sem compressao; ver converter_produtos */

#define STATUS_ATIVO    'A'
#define STATUS_REMOVIDO 'R'

#define ID_MAXIMO    9999999999LL
#define PRECO_MAXIMO 99999999.99

typedef struct {
    int64_t id;
    char    marca[TAM_MARCA + 1];          /* sem espacos finais, terminada em '\0' */
    char    categoria[TAM_CATEGORIA + 1];
    double  preco;
    char    status;
} Produto;

/* Contador de registros lidos do disco (para comparar metodos de busca). */
extern long produto_leituras;

int  produto_valido(const Produto *p);
/* 0 ok; -1 se a categoria nao puder ser codificada (dicionario cheio) ou o dicionario nao puder ser gravado */
int  produto_codificar(const Produto *p, char buf[TAM_REGISTRO]);
int  produto_decodificar(const char buf[TAM_REGISTRO], Produto *p);

long produto_num_registros(FILE *f);
int  produto_posicionar(FILE *f, long pos);        /* fseek para o registro 'pos' */
int  produto_ler(FILE *f, long pos, Produto *p);   /* fseek + leitura           */
int  produto_ler_seq(FILE *f, Produto *p);         /* le na posicao atual       */
int  produto_gravar(FILE *f, long pos, const Produto *p);
int  produto_gravar_seq(FILE *f, const Produto *p);
void produto_imprimir(const Produto *p, long pos, const char *origem);

/* Confere se o tamanho do arquivo e multiplo do registro atual; recusa o formato antigo (93 bytes) com mensagem. */
int  produto_formato_valido(FILE *f, const char *caminho);

/* Dicionario de categorias (produtos.dic). abrir: carrega se existir, senao comeca vazio (0 ok, 1 nao existia, -1 invalido).
   novo: comeca vazio e ignora arquivo anterior (usado pelo gerador e pelo conversor).
   Categoria nova e gravada em disco na hora, para o produtos.bin nunca ficar sem o dicionario. */
int  produto_dicionario_abrir(const char *dir);
int  produto_dicionario_novo(const char *dir);
int  produto_dicionario_salvar(void);
const Dicionario *produto_dicionario(void);

#endif
