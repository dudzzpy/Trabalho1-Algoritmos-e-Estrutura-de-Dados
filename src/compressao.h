/*
 * compressao.h - Compressao por CODIFICACAO DE DICIONARIO (sem perdas) do campo categoria.
 *
 * O texto da categoria (ate 40 caracteres, com poucos valores distintos) e trocado por um
 * codigo de 1 byte. O registro continua com TAMANHO FIXO (so fica menor), entao
 * posicao = n * tamanho continua valendo para fseek e para os indices.
 *
 *   codigo 0        = categoria vazia (muitos produtos do dataset nao tem categoria)
 *   codigos 1..255  = entradas do dicionario, na ordem em que apareceram
 *
 * O dicionario fica gravado em texto em produtos.dic e e necessario para LER o produtos.bin.
 * E extensivel: uma categoria nova recebe o proximo codigo (ate 255 categorias distintas).
 */
#ifndef COMPRESSAO_H
#define COMPRESSAO_H

#define DIC_MAX_ENTRADAS 255
#define DIC_TAM_TEXTO    40

typedef struct {
    int  n;                                              /* entradas em uso; codigo = indice + 1 */
    int  alterado;                                       /* mudou desde a ultima gravacao */
    char texto[DIC_MAX_ENTRADAS][DIC_TAM_TEXTO + 1];
} Dicionario;

void dic_iniciar(Dicionario *d);                          /* dicionario vazio */
/* Codigo do texto: "" -> 0; existente -> 1..255; novo e inserir != 0 -> cadastra.
   Retorna -1 se o texto nao existe e nao deve inserir, e longo demais ou o dicionario esta cheio. */
int  dic_codigo(Dicionario *d, const char *texto, int inserir);
/* Texto do codigo (0 -> ""), ou NULL se o codigo for invalido. */
const char *dic_texto(const Dicionario *d, int codigo);
int  dic_salvar(Dicionario *d, const char *caminho);      /* 0 ok, -1 erro */
/* 0 ok, 1 arquivo nao existe (dicionario inalterado), -1 arquivo invalido (dicionario inalterado) */
int  dic_carregar(Dicionario *d, const char *caminho);

#endif
