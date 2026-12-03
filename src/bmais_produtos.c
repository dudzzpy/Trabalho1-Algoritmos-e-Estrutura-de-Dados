#include "bmais_produtos.h"
#include "tempo.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int bmais_produtos_criar(TabelaProdutos *t, ArvoreBMais *a, ModoCargaBMais modo)
{
    bmais_liberar(a);
    int64_t *chaves = NULL, *pos = NULL;
    size_t n_ativos = 0;
    int erro = 0;

    if (modo == CARGA_ORDENADA && t->n_dados > 0) {
        chaves = malloc((size_t)t->n_dados * sizeof *chaves);
        pos = malloc((size_t)t->n_dados * sizeof *pos);
        if (!chaves || !pos) { free(chaves); free(pos); return -1; }
    }

    /* arquivo principal: ordenado, lido em sequencia */
    if (produto_posicionar(t->dados, 0) != 0) erro = 1;
    for (long i = 0; !erro && i < t->n_dados; i++) {
        Produto p;
        if (produto_ler_seq(t->dados, &p) != 0) { erro = 1; break; }
        if (p.status != STATUS_ATIVO) continue;              /* removidos nao entram na arvore */
        if (modo == CARGA_ORDENADA) { chaves[n_ativos] = p.id; pos[n_ativos] = i; n_ativos++; }
        else if (bmais_inserir(a, p.id, i) < 0) erro = 1;
    }
    if (!erro && modo == CARGA_ORDENADA && bmais_carga_ordenada(a, chaves, pos, n_ativos) != 0) erro = 1;
    free(chaves);
    free(pos);

    /* overflow: nao ordenado; cada registro ativo entra por insercao comum */
    if (!erro && produto_posicionar(t->ovf, 0) != 0) erro = 1;
    for (long i = 0; !erro && i < t->n_ovf; i++) {
        Produto p;
        if (produto_ler_seq(t->ovf, &p) != 0) { erro = 1; break; }
        if (p.status == STATUS_ATIVO && bmais_inserir(a, p.id, bmais_pos_overflow(i)) < 0) erro = 1;
    }
    if (erro) { bmais_liberar(a); return -1; }
    return 0;
}

Local bmais_produtos_buscar(TabelaProdutos *t, const ArvoreBMais *a, int64_t id, Produto *out, long *pos)
{
    int64_t p;
    if (!bmais_buscar(a, id, &p)) return NAO_ENCONTRADO;
    FILE *f = p >= 0 ? t->dados : t->ovf;
    long i = (long)(p >= 0 ? p : -p - 1);
    if (produto_ler(f, i, out) != 0 || out->id != id || out->status != STATUS_ATIVO) return NAO_ENCONTRADO;
    if (pos) *pos = i;
    return p >= 0 ? NO_PRINCIPAL : NO_OVERFLOW;
}

int bmais_produtos_inserir(TabelaProdutos *t, ArvoreBMais *a, const Produto *p,
                           int64_t *ns_arquivo, int64_t *ns_indice)
{
    int64_t t0 = tempo_ns();
    int r = tabela_inserir(t, p);
    int64_t t1 = tempo_ns();
    if (r == 0) {
        if (bmais_inserir(a, p->id, bmais_pos_overflow(t->n_ovf - 1)) < 0) r = -2;
    } else if (r == 1) {
        if (bmais_produtos_criar(t, a, CARGA_ORDENADA) != 0) r = -2;   /* reorganizou: posicoes mudaram */
    }
    int64_t t2 = tempo_ns();
    if (ns_arquivo) *ns_arquivo = t1 - t0;
    if (ns_indice) *ns_indice = t2 - t1;
    return r;
}

int bmais_produtos_remover(TabelaProdutos *t, ArvoreBMais *a, int64_t id,
                           int64_t *ns_arquivo, int64_t *ns_indice)
{
    int64_t t0 = tempo_ns();
    int r = tabela_remover(t, id);
    int64_t t1 = tempo_ns();
    if (r == 1) bmais_remover(a, id);
    int64_t t2 = tempo_ns();
    if (ns_arquivo) *ns_arquivo = t1 - t0;
    if (ns_indice) *ns_indice = t2 - t1;
    return r;
}

int bmais_produtos_equivalentes(const ArvoreBMais *a, const ArvoreBMais *b)
{
    if (a->n_chaves != b->n_chaves) return 0;
    if (!a->raiz || !b->raiz) return a->n_chaves == 0;
    const NoBMais *f = b->raiz;
    while (!f->eh_folha) f = f->u.interno.filhos[0];
    for (; f; f = f->u.folha.prox)
        for (int i = 0; i < f->n; i++) {
            int64_t pos;
            if (!bmais_buscar(a, f->u.folha.entradas[i].chave, &pos) || pos != f->u.folha.entradas[i].pos) return 0;
        }
    return 1;
}

static void imprimir_endereco(int64_t pos)
{
    if (pos >= 0) printf("principal #%" PRId64, pos);
    else printf("overflow #%" PRId64, -pos - 1);
}

void bmais_produtos_mostrar_folha(const ArvoreBMais *a, int64_t chave)
{
    if (!a->raiz) { puts("Arvore vazia."); return; }
    printf("\nCaminho da busca pelo id %" PRId64 " (altura %d):\n", chave, a->altura);
    const NoBMais *no = a->raiz;
    int nivel = 1;
    while (!no->eh_folha) {
        int i = 0;
        while (i < no->n && no->u.interno.chaves[i] <= chave) i++;
        if (no->n > 0)
            printf("  nivel %d (no interno): %d chaves [%" PRId64 " .. %" PRId64 "] -> filho %d de %d\n",
                   nivel, no->n, no->u.interno.chaves[0], no->u.interno.chaves[no->n - 1], i + 1, no->n + 1);
        no = no->u.interno.filhos[i];
        nivel++;
    }
    printf("  nivel %d (folha): %d entradas%s\n", nivel, no->n, no->u.folha.prox ? ", encadeada com a proxima folha" : ", ultima folha");
    if (no->n == 0) { puts("  folha vazia."); return; }
    printf("\nFolha: ids %" PRId64 " .. %" PRId64 "\n", no->u.folha.entradas[0].chave, no->u.folha.entradas[no->n - 1].chave);
    int mostrar_tudo = no->n <= 12;
    for (int i = 0; i < no->n; i++) {
        if (!mostrar_tudo && i == 5) { printf("  ... (%d entradas ocultas)\n", no->n - 10); i = no->n - 6; continue; }
        const EntradaFolha *e = &no->u.folha.entradas[i];
        printf("  %" PRId64 " -> ", e->chave);
        imprimir_endereco(e->pos);
        puts(e->chave == chave ? "   <-- id procurado" : "");
    }
}
