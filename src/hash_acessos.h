#ifndef HASH_ACESSOS_H
#define HASH_ACESSOS_H
#include "acessos.h"
#include <stddef.h>

/* Encadeamento separado: uma chave por usuario, varias posicoes por chave. */
#define HASH_BALDES 32749u
#define HASH_EXEMPLOS 10

typedef struct PosicaoHash {
    int64_t posicao;
    struct PosicaoHash *prox;
} PosicaoHash;

typedef struct UsuarioHash {
    int64_t id_usuario;
    size_t quantidade;
    PosicaoHash *inicio, *fim;
    struct UsuarioHash *prox;
} UsuarioHash;

typedef struct {
    UsuarioHash **baldes;
    size_t capacidade, usuarios, registros, ocupados, colisoes, maior_cadeia;
} HashAcessos;

typedef struct {
    int64_t *posicoes;
    size_t quantidade, capacidade;
    Acesso exemplos[HASH_EXEMPLOS];
} ResultadoHash;

size_t hash_funcao(int64_t id, size_t capacidade);
int hash_criar(HashAcessos *h, TabelaAcessos *t);
void hash_liberar(HashAcessos *h);
const UsuarioHash *hash_buscar(const HashAcessos *h, int64_t id);
int hash_consultar(const HashAcessos *h, TabelaAcessos *t, int64_t id, ResultadoHash *r);
int hash_busca_exaustiva(TabelaAcessos *t, int64_t id, ResultadoHash *r);
void hash_resultado_liberar(ResultadoHash *r);
int hash_resultados_iguais(const ResultadoHash *a, const ResultadoHash *b);
void hash_mostrar_balde(const HashAcessos *h, size_t balde);
/* Tempo de parede monotono em milissegundos. */
double hash_agora_ms(void);
#endif
