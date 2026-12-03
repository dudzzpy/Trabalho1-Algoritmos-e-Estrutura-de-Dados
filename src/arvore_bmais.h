/*
 * arvore_bmais.h - Arvore B+ EM MEMORIA (chave int64 -> valor int64).
 *
 * ORDEM DEFINIDA PELO TAMANHO DA PAGINA
 *   Cada no ocupa uma pagina de PAGINA_BYTES (padrao 4096). Layout de um no:
 *     cabecalho ........ 8 bytes (n de chaves, tipo do no)
 *     no INTERNO ....... n chaves (8 B) + n+1 ponteiros para filhos (8 B)
 *     no FOLHA ......... ponteiro para a proxima folha (8 B) + n entradas (chave 8 B + valor 8 B)
 *   Com 64 bits:  8 + 8n + 8(n+1) <= 4096   =>   n <= 255 chaves por no (256 filhos)
 *                 8 + 8 + 16n     <= 4096   =>   n <= 255 entradas por folha
 *   Logo ORDEM = 255 chaves/no (grau maximo 256), calculada por BMAIS_MAX_CHAVES.
 *
 * B+ : os valores (enderecos dos registros) ficam SO nas folhas; os nos internos tem
 *   apenas chaves separadoras. As folhas sao encadeadas (consulta por intervalo).
 *
 * REMOCAO: "preguicosa" (lazy deletion): a entrada e retirada da folha sem fundir ou
 *   redistribuir nos. A arvore continua correta (so pode ficar com folhas pouco
 *   ocupadas); uma reconstrucao devolve o balanceamento/ocupacao ideais.
 */
#ifndef ARVORE_BMAIS_H
#define ARVORE_BMAIS_H

#include <stddef.h>
#include <stdint.h>

#ifndef PAGINA_BYTES
#define PAGINA_BYTES 4096
#endif

#define BMAIS_MAX_CHAVES ((PAGINA_BYTES - 16) / 16)   /* ordem: chaves por no */
#define BMAIS_MAX_FILHOS (BMAIS_MAX_CHAVES + 1)

_Static_assert(BMAIS_MAX_CHAVES >= 3, "PAGINA_BYTES deve ser >= 64");

typedef struct {
    int64_t chave;
    int64_t pos;      /* endereco do registro (ver convencao de quem usa a arvore) */
} EntradaFolha;

typedef struct NoBMais {
    uint16_t n;                 /* chaves/entradas em uso */
    uint8_t  eh_folha;
    uint8_t  reservado[5];
    union {
        struct {
            int64_t chaves[BMAIS_MAX_CHAVES];
            struct NoBMais *filhos[BMAIS_MAX_FILHOS];
        } interno;
        struct {
            struct NoBMais *prox;
            EntradaFolha entradas[BMAIS_MAX_CHAVES];
        } folha;
    } u;
} NoBMais;

_Static_assert(sizeof(NoBMais) <= PAGINA_BYTES, "no da arvore B+ nao cabe na pagina");

typedef struct {
    NoBMais *raiz;
    size_t   n_chaves;   /* entradas armazenadas */
    size_t   n_nos;      /* paginas alocadas */
    int      altura;     /* niveis da raiz ate a folha (1 = so uma folha) */
} ArvoreBMais;

typedef struct {
    int    altura;
    size_t n_folhas, n_internos, n_chaves, bytes;
    double ocupacao_folhas;   /* n_chaves / (n_folhas * ordem), de 0 a 1 */
} BMaisStats;

void bmais_iniciar(ArvoreBMais *a);
void bmais_liberar(ArvoreBMais *a);

/* 0 inseriu, 1 chave ja existe, -1 sem memoria */
int  bmais_inserir(ArvoreBMais *a, int64_t chave, int64_t pos);
/* 1 achou (preenche *pos), 0 nao achou */
int  bmais_buscar(const ArvoreBMais *a, int64_t chave, int64_t *pos);
/* 1 removeu, 0 nao achou (remocao preguicosa) */
int  bmais_remover(ArvoreBMais *a, int64_t chave);
/* Entradas com ini <= chave <= fim, em ordem. Grava ate 'max' valores em pos_out (pode ser NULL).
   Retorna o total de entradas no intervalo. */
size_t bmais_intervalo(const ArvoreBMais *a, int64_t ini, int64_t fim, int64_t *pos_out, size_t max);

/* Carga em massa a partir de chaves ESTRITAMENTE crescentes (arvore vazia).
   Folhas preenchidas por igual, sem divisoes. 0 ok, -1 erro (entrada invalida ou memoria). */
int  bmais_carga_ordenada(ArvoreBMais *a, const int64_t *chaves, const int64_t *pos, size_t n);

void bmais_estatisticas(const ArvoreBMais *a, BMaisStats *s);
/* Confere ordenacao, limites dos separadores, altura uniforme, encadeamento e contagem. 0 = valida. */
int  bmais_validar(const ArvoreBMais *a);

#endif
