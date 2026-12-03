#include "arvore_bmais.h"
#include <stdlib.h>
#include <string.h>

#define MAXC BMAIS_MAX_CHAVES
#define MAXF BMAIS_MAX_FILHOS

void bmais_iniciar(ArvoreBMais *a)
{
    memset(a, 0, sizeof *a);
}

static void liberar_no(NoBMais *no)
{
    if (!no) return;
    if (!no->eh_folha)
        for (int i = 0; i <= no->n; i++) liberar_no(no->u.interno.filhos[i]);
    free(no);
}

void bmais_liberar(ArvoreBMais *a)
{
    liberar_no(a->raiz);
    bmais_iniciar(a);
}

static NoBMais *novo_no(ArvoreBMais *a, int folha)
{
    NoBMais *no = calloc(1, sizeof *no);
    if (!no) return NULL;
    no->eh_folha = (uint8_t)folha;
    a->n_nos++;
    return no;
}

/* Primeira posicao da folha com chave >= 'chave' (n se nao houver). */
static int limite_inferior_folha(const NoBMais *f, int64_t chave)
{
    int lo = 0, hi = f->n;
    while (lo < hi) {
        int meio = lo + (hi - lo) / 2;
        if (f->u.folha.entradas[meio].chave < chave) lo = meio + 1;
        else hi = meio;
    }
    return lo;
}

/* Quantidade de chaves separadoras <= 'chave' = indice do filho por onde descer. */
static int indice_filho(const NoBMais *no, int64_t chave)
{
    int lo = 0, hi = no->n;
    while (lo < hi) {
        int meio = lo + (hi - lo) / 2;
        if (no->u.interno.chaves[meio] <= chave) lo = meio + 1;
        else hi = meio;
    }
    return lo;
}

static NoBMais *achar_folha(const ArvoreBMais *a, int64_t chave)
{
    NoBMais *no = a->raiz;
    while (no && !no->eh_folha) no = no->u.interno.filhos[indice_filho(no, chave)];
    return no;
}

int bmais_buscar(const ArvoreBMais *a, int64_t chave, int64_t *pos)
{
    const NoBMais *f = achar_folha(a, chave);
    if (!f) return 0;
    int i = limite_inferior_folha(f, chave);
    if (i < f->n && f->u.folha.entradas[i].chave == chave) {
        if (pos) *pos = f->u.folha.entradas[i].pos;
        return 1;
    }
    return 0;
}

/* ---------- insercao ---------- */

typedef struct {
    int      houve;      /* o no filho foi dividido */
    int64_t  chave;      /* chave separadora a subir */
    NoBMais *direita;    /* novo no a direita */
} Divisao;

static int inserir_rec(ArvoreBMais *a, NoBMais *no, int64_t chave, int64_t pos, Divisao *div)
{
    div->houve = 0;

    if (no->eh_folha) {
        EntradaFolha *e = no->u.folha.entradas;
        int i = limite_inferior_folha(no, chave);
        if (i < no->n && e[i].chave == chave) return 1;
        EntradaFolha nova = { chave, pos };

        if (no->n < MAXC) {
            memmove(&e[i + 1], &e[i], (size_t)(no->n - i) * sizeof *e);
            e[i] = nova;
            no->n++;
            return 0;
        }
        /* folha cheia: divide MAXC+1 entradas entre a folha atual e uma nova */
        EntradaFolha tmp[MAXC + 1];
        memcpy(tmp, e, (size_t)i * sizeof *e);
        tmp[i] = nova;
        memcpy(tmp + i + 1, e + i, (size_t)(MAXC - i) * sizeof *e);
        int total = MAXC + 1, esq = (total + 1) / 2, dir = total - esq;

        NoBMais *novo = novo_no(a, 1);
        if (!novo) return -1;
        memcpy(e, tmp, (size_t)esq * sizeof *e);
        no->n = (uint16_t)esq;
        memcpy(novo->u.folha.entradas, tmp + esq, (size_t)dir * sizeof *e);
        novo->n = (uint16_t)dir;
        novo->u.folha.prox = no->u.folha.prox;
        no->u.folha.prox = novo;
        div->houve = 1;
        div->chave = novo->u.folha.entradas[0].chave;   /* B+: a chave tambem permanece na folha */
        div->direita = novo;
        return 0;
    }

    int i = indice_filho(no, chave);
    Divisao df;
    int r = inserir_rec(a, no->u.interno.filhos[i], chave, pos, &df);
    if (r != 0 || !df.houve) return r;

    int64_t *ch = no->u.interno.chaves;
    NoBMais **fi = no->u.interno.filhos;
    if (no->n < MAXC) {
        memmove(&ch[i + 1], &ch[i], (size_t)(no->n - i) * sizeof *ch);
        memmove(&fi[i + 2], &fi[i + 1], (size_t)(no->n - i) * sizeof *fi);
        ch[i] = df.chave;
        fi[i + 1] = df.direita;
        no->n++;
        return 0;
    }
    /* no interno cheio: divide; a chave do meio SOBE (nao fica em nenhum dos dois) */
    int64_t tk[MAXC + 1];
    NoBMais *tf[MAXC + 2];
    memcpy(tk, ch, (size_t)i * sizeof *ch);
    tk[i] = df.chave;
    memcpy(tk + i + 1, ch + i, (size_t)(MAXC - i) * sizeof *ch);
    memcpy(tf, fi, (size_t)(i + 1) * sizeof *fi);
    tf[i + 1] = df.direita;
    memcpy(tf + i + 2, fi + i + 1, (size_t)(MAXC - i) * sizeof *fi);

    int total = MAXC + 1, esq = total / 2, dir = total - esq - 1;
    NoBMais *novo = novo_no(a, 0);
    if (!novo) return -1;
    memcpy(ch, tk, (size_t)esq * sizeof *ch);
    memcpy(fi, tf, (size_t)(esq + 1) * sizeof *fi);
    no->n = (uint16_t)esq;
    memcpy(novo->u.interno.chaves, tk + esq + 1, (size_t)dir * sizeof *ch);
    memcpy(novo->u.interno.filhos, tf + esq + 1, (size_t)(dir + 1) * sizeof *fi);
    novo->n = (uint16_t)dir;
    div->houve = 1;
    div->chave = tk[esq];
    div->direita = novo;
    return 0;
}

int bmais_inserir(ArvoreBMais *a, int64_t chave, int64_t pos)
{
    if (!a->raiz) {
        a->raiz = novo_no(a, 1);
        if (!a->raiz) return -1;
        a->altura = 1;
    }
    Divisao d;
    int r = inserir_rec(a, a->raiz, chave, pos, &d);
    if (r != 0) return r;
    a->n_chaves++;
    if (d.houve) {
        NoBMais *raiz = novo_no(a, 0);
        if (!raiz) return -1;   /* a chave ja foi inserida; so nao cresceu a raiz */
        raiz->n = 1;
        raiz->u.interno.chaves[0] = d.chave;
        raiz->u.interno.filhos[0] = a->raiz;
        raiz->u.interno.filhos[1] = d.direita;
        a->raiz = raiz;
        a->altura++;
    }
    return 0;
}

/* ---------- remocao preguicosa ---------- */

int bmais_remover(ArvoreBMais *a, int64_t chave)
{
    NoBMais *f = achar_folha(a, chave);
    if (!f) return 0;
    int i = limite_inferior_folha(f, chave);
    if (i >= f->n || f->u.folha.entradas[i].chave != chave) return 0;
    memmove(&f->u.folha.entradas[i], &f->u.folha.entradas[i + 1],
            (size_t)(f->n - i - 1) * sizeof(EntradaFolha));
    f->n--;
    a->n_chaves--;
    return 1;
}

/* ---------- consulta por intervalo (percorre as folhas encadeadas) ---------- */

size_t bmais_intervalo(const ArvoreBMais *a, int64_t ini, int64_t fim, int64_t *pos_out, size_t max)
{
    size_t total = 0;
    const NoBMais *f = achar_folha(a, ini);
    int i = f ? limite_inferior_folha(f, ini) : 0;
    while (f) {
        for (; i < f->n; i++) {
            if (f->u.folha.entradas[i].chave > fim) return total;
            if (pos_out && total < max) pos_out[total] = f->u.folha.entradas[i].pos;
            total++;
        }
        f = f->u.folha.prox;
        i = 0;
    }
    return total;
}

/* ---------- carga em massa ---------- */

int bmais_carga_ordenada(ArvoreBMais *a, const int64_t *chaves, const int64_t *pos, size_t n)
{
    if (a->raiz) return -1;
    for (size_t i = 1; i < n; i++)
        if (chaves[i] <= chaves[i - 1]) return -1;
    if (n == 0) return 0;

    /* n entradas distribuidas por igual em nf folhas (nenhuma fica quase vazia) */
    size_t nf = (n + MAXC - 1) / MAXC, base = n / nf, extra = n % nf;
    NoBMais **nivel = malloc(nf * sizeof *nivel);
    int64_t *minimos = malloc(nf * sizeof *minimos);
    if (!nivel || !minimos) { free(nivel); free(minimos); return -1; }

    size_t k = 0;
    NoBMais *anterior = NULL;
    for (size_t f = 0; f < nf; f++) {
        size_t tam = base + (f < extra ? 1 : 0);
        NoBMais *no = novo_no(a, 1);
        if (!no) { free(nivel); free(minimos); return -1; }   /* nos ja criados nao sao recuperados */
        for (size_t j = 0; j < tam; j++, k++) {
            no->u.folha.entradas[j].chave = chaves[k];
            no->u.folha.entradas[j].pos = pos[k];
        }
        no->n = (uint16_t)tam;
        if (anterior) anterior->u.folha.prox = no;
        anterior = no;
        nivel[f] = no;
        minimos[f] = no->u.folha.entradas[0].chave;
    }
    size_t cont = nf;
    int altura = 1;

    /* niveis internos: grupos de ate MAXF filhos, tambem distribuidos por igual */
    while (cont > 1) {
        size_t ng = (cont + MAXF - 1) / MAXF, b = cont / ng, e = cont % ng;
        NoBMais **prox = malloc(ng * sizeof *prox);
        int64_t *pmin = malloc(ng * sizeof *pmin);
        if (!prox || !pmin) { free(prox); free(pmin); free(nivel); free(minimos); return -1; }
        size_t c = 0;
        for (size_t g = 0; g < ng; g++) {
            size_t tam = b + (g < e ? 1 : 0);
            NoBMais *no = novo_no(a, 0);
            if (!no) { free(prox); free(pmin); free(nivel); free(minimos); return -1; }
            for (size_t j = 0; j < tam; j++) {
                no->u.interno.filhos[j] = nivel[c + j];
                if (j > 0) no->u.interno.chaves[j - 1] = minimos[c + j];
            }
            no->n = (uint16_t)(tam - 1);
            prox[g] = no;
            pmin[g] = minimos[c];
            c += tam;
        }
        free(nivel); free(minimos);
        nivel = prox; minimos = pmin;
        cont = ng;
        altura++;
    }
    a->raiz = nivel[0];
    a->n_chaves = n;
    a->altura = altura;
    free(nivel);
    free(minimos);
    return 0;
}

/* ---------- estatisticas e validacao ---------- */

static void contar(const NoBMais *no, BMaisStats *s)
{
    if (no->eh_folha) { s->n_folhas++; return; }
    s->n_internos++;
    for (int i = 0; i <= no->n; i++) contar(no->u.interno.filhos[i], s);
}

void bmais_estatisticas(const ArvoreBMais *a, BMaisStats *s)
{
    memset(s, 0, sizeof *s);
    s->altura = a->altura;
    s->n_chaves = a->n_chaves;
    if (!a->raiz) return;
    contar(a->raiz, s);
    s->bytes = a->n_nos * sizeof(NoBMais);
    s->ocupacao_folhas = (double)a->n_chaves / ((double)s->n_folhas * MAXC);
}

static int validar_no(const NoBMais *no, int nivel, int *nivel_folha,
                      int tem_min, int64_t min, int tem_max, int64_t max, size_t *contagem)
{
    if (no->n > MAXC) return -1;
    if (no->eh_folha) {
        if (*nivel_folha == 0) *nivel_folha = nivel;
        else if (*nivel_folha != nivel) return -1;               /* folhas em niveis diferentes */
        for (int i = 0; i < no->n; i++) {
            int64_t c = no->u.folha.entradas[i].chave;
            if (i > 0 && c <= no->u.folha.entradas[i - 1].chave) return -1;
            if (tem_min && c < min) return -1;
            if (tem_max && c >= max) return -1;
        }
        *contagem += no->n;
        return 0;
    }
    if (no->n < 1) return -1;
    for (int i = 0; i < no->n; i++) {
        int64_t c = no->u.interno.chaves[i];
        if (i > 0 && c <= no->u.interno.chaves[i - 1]) return -1;
        if (tem_min && c < min) return -1;
        if (tem_max && c >= max) return -1;
    }
    for (int i = 0; i <= no->n; i++) {
        const NoBMais *f = no->u.interno.filhos[i];
        if (!f) return -1;
        int fmin = i > 0 || tem_min, fmax = i < no->n || tem_max;
        int64_t vmin = i > 0 ? no->u.interno.chaves[i - 1] : min;
        int64_t vmax = i < no->n ? no->u.interno.chaves[i] : max;
        if (validar_no(f, nivel + 1, nivel_folha, fmin, vmin, fmax, vmax, contagem) != 0) return -1;
    }
    return 0;
}

int bmais_validar(const ArvoreBMais *a)
{
    if (!a->raiz) return a->n_chaves == 0 ? 0 : -1;
    int nivel_folha = 0;
    size_t contagem = 0;
    if (validar_no(a->raiz, 1, &nivel_folha, 0, 0, 0, 0, &contagem) != 0) return -1;
    if (nivel_folha != a->altura || contagem != a->n_chaves) return -1;

    /* encadeamento das folhas: percorre da mais a esquerda e confere ordem global e total */
    const NoBMais *f = a->raiz;
    while (!f->eh_folha) f = f->u.interno.filhos[0];
    size_t via_cadeia = 0;
    int tem_ant = 0;
    int64_t ant = 0;
    for (; f; f = f->u.folha.prox) {
        for (int i = 0; i < f->n; i++) {
            int64_t c = f->u.folha.entradas[i].chave;
            if (tem_ant && c <= ant) return -1;
            ant = c; tem_ant = 1;
        }
        via_cadeia += f->n;
    }
    return via_cadeia == a->n_chaves ? 0 : -1;
}
