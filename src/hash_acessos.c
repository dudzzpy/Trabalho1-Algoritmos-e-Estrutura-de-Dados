#define _POSIX_C_SOURCE 200809L
#include "hash_acessos.h"
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

size_t hash_funcao(int64_t id, size_t capacidade) {
    return (size_t)((uint64_t)id % capacidade);
}

const UsuarioHash *hash_buscar(const HashAcessos *h, int64_t id) {
    if (!h || !h->baldes || id < 0) return NULL;
    size_t i = hash_funcao(id, h->capacidade);
    for (UsuarioHash *u = h->baldes[i]; u; u = u->prox)
        if (u->id_usuario == id) return u;
    return NULL;
}

static int inserir_posicao(HashAcessos *h, int64_t id, int64_t posicao) {
    size_t i = hash_funcao(id, h->capacidade), cadeia = 0;
    UsuarioHash *u = h->baldes[i];
    while (u && u->id_usuario != id) { u = u->prox; ++cadeia; }
    if (!u) {
        u = calloc(1, sizeof *u);
        if (!u) return -1;
        u->id_usuario = id;
        u->prox = h->baldes[i];
        h->baldes[i] = u;
        ++h->usuarios;
        if (cadeia) ++h->colisoes; /* chaves diferentes, mesmo balde */
        else ++h->ocupados;
        if (cadeia + 1 > h->maior_cadeia) h->maior_cadeia = cadeia + 1;
    }
    PosicaoHash *p = malloc(sizeof *p);
    if (!p) return -1;
    p->posicao = posicao;
    p->prox = NULL;
    /* A ordem de leitura do arquivo e preservada dentro de cada usuario. */
    if (u->fim) u->fim->prox = p;
    else u->inicio = p;
    u->fim = p;
    ++u->quantidade;
    ++h->registros;
    return 0;
}

void hash_liberar(HashAcessos *h) {
    if (!h) return;
    if (h->baldes) {
        for (size_t i = 0; i < h->capacidade; ++i) {
            UsuarioHash *u = h->baldes[i];
            while (u) {
                PosicaoHash *p = u->inicio;
                while (p) { PosicaoHash *prox = p->prox; free(p); p = prox; }
                UsuarioHash *prox = u->prox;
                free(u);
                u = prox;
            }
        }
        free(h->baldes);
    }
    memset(h, 0, sizeof *h);
}

int hash_criar(HashAcessos *h, TabelaAcessos *t) {
    /* Na recriacao, o indice anterior e descartado, inclusive se houver erro. */
    hash_liberar(h);
    if (!t || !t->arquivo_dados) return -1;
    h->capacidade = HASH_BALDES;
    h->baldes = calloc(h->capacidade, sizeof *h->baldes);
    if (!h->baldes) { hash_liberar(h); return -1; }
    for (int64_t i = 0; i < t->quantidade; ++i) {
        Acesso a;
        if (acesso_ler(t->arquivo_dados, i, &a) || inserir_posicao(h, a.id_usuario, i)) {
            hash_liberar(h);
            return -1;
        }
    }
    return 0;
}

static int adicionar_resultado(ResultadoHash *r, int64_t pos, const Acesso *a) {
    if (r->quantidade == r->capacidade) {
        size_t nova = r->capacidade ? r->capacidade * 2 : 16;
        if (nova < r->capacidade || nova > SIZE_MAX / sizeof *r->posicoes) return -1;
        int64_t *p = realloc(r->posicoes, nova * sizeof *p);
        if (!p) return -1;
        r->posicoes = p;
        r->capacidade = nova;
    }
    if (r->quantidade < HASH_EXEMPLOS) r->exemplos[r->quantidade] = *a;
    r->posicoes[r->quantidade++] = pos;
    return 0;
}

int hash_consultar(const HashAcessos *h, TabelaAcessos *t, int64_t id, ResultadoHash *r) {
    if (!h || !h->baldes || !t->arquivo_dados || h->registros != (size_t)t->quantidade) return -1;
    r->quantidade = 0;
    const UsuarioHash *u = hash_buscar(h, id);
    if (!u) return 0;
    for (PosicaoHash *p = u->inicio; p; p = p->prox) {
        Acesso a;
        if (acesso_ler(t->arquivo_dados, p->posicao, &a) || a.id_usuario != id ||
            adicionar_resultado(r, p->posicao, &a)) return -1;
    }
    return 0;
}

int hash_busca_exaustiva(TabelaAcessos *t, int64_t id, ResultadoHash *r) {
    if (!t->arquivo_dados) return -1;
    r->quantidade = 0;
    for (int64_t i = 0; i < t->quantidade; ++i) {
        Acesso a;
        if (acesso_ler(t->arquivo_dados, i, &a)) return -1;
        if (a.id_usuario == id && adicionar_resultado(r, i, &a)) return -1;
    }
    return 0;
}

void hash_resultado_liberar(ResultadoHash *r) {
    free(r->posicoes);
    memset(r, 0, sizeof *r);
}

int hash_resultados_iguais(const ResultadoHash *a, const ResultadoHash *b) {
    return a->quantidade == b->quantidade && (!a->quantidade ||
        memcmp(a->posicoes, b->posicoes, a->quantidade * sizeof *a->posicoes) == 0);
}

/* Exibe as listas que realmente compoem o balde em memoria. */
void hash_mostrar_balde(const HashAcessos *h, size_t balde) {
    if (!h->baldes) { puts("Crie a hash primeiro (opcao 9)."); return; }
    if (balde >= h->capacidade) { puts("Balde invalido."); return; }
    const UsuarioHash *u = h->baldes[balde];
    printf("\nBalde: %zu\nColisoes: %s\n", balde, u && u->prox ? "sim" : "nao");
    if (!u) { puts("Balde vazio."); return; }
    for (; u; u = u->prox) {
        printf("Usuario %" PRId64 " -> [", u->id_usuario);
        for (const PosicaoHash *p = u->inicio; p; p = p->prox)
            printf("%" PRId64 "%s", p->posicao, p->prox ? ", " : "");
        puts("]");
    }
}

double hash_agora_ms(void) {
#ifdef _WIN32
    LARGE_INTEGER freq, agora;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&agora);
    return 1000.0 * (double)agora.QuadPart / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return 1000.0 * ts.tv_sec + ts.tv_nsec / 1000000.0;
#endif
}
