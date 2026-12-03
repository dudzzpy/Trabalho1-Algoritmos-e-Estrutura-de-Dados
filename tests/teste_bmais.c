/* Teste da arvore B+ contra um modelo simples (vetor), com insercoes, remocoes, carga em massa e intervalos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arvore_bmais.h"

#define ESPACO 4000
static int falhas = 0;
static long verificacoes = 0;
#define CHECK(c, m) do { verificacoes++; if (!(c)) { falhas++; if (falhas < 12) printf("FALHA: %s (linha %d)\n", m, __LINE__); } } while (0)

static uint64_t estado = 88172645463325252ull;
static uint64_t rnd(void) { estado ^= estado << 13; estado ^= estado >> 7; estado ^= estado << 17; return estado; }

static char    presente[ESPACO];
static int64_t valor[ESPACO];
static int64_t chave_de(int k) { return (int64_t)(k - 1000) * 13; }   /* inclui chaves negativas */

static void limpar_modelo(void) { memset(presente, 0, sizeof presente); }

static void conferir(const ArvoreBMais *a, const char *fase)
{
    size_t n = 0;
    CHECK(bmais_validar(a) == 0, "estrutura valida");
    for (int k = 0; k < ESPACO; k++) {
        int64_t p = -1;
        int achou = bmais_buscar(a, chave_de(k), &p);
        CHECK(achou == presente[k], "existencia");
        if (achou) CHECK(p == valor[k], "valor");
        n += (size_t)presente[k];
    }
    CHECK(a->n_chaves == n, "contagem de chaves");
    CHECK(!bmais_buscar(a, chave_de(0) - 1, NULL) && !bmais_buscar(a, chave_de(ESPACO) + 1, NULL), "chaves fora do espaco");
    /* intervalos aleatorios */
    for (int t = 0; t < 20; t++) {
        int x = (int)(rnd() % ESPACO), y = x + (int)(rnd() % 300);
        if (y >= ESPACO) y = ESPACO - 1;
        int64_t saida[ESPACO]; size_t esperado = 0; int64_t exp_pos[ESPACO];
        for (int k = x; k <= y; k++) if (presente[k]) exp_pos[esperado++] = valor[k];
        size_t total = bmais_intervalo(a, chave_de(x), chave_de(y), saida, ESPACO);
        CHECK(total == esperado, "intervalo: total");
        CHECK(memcmp(saida, exp_pos, esperado * sizeof(int64_t)) == 0, "intervalo: valores em ordem");
    }
    (void)fase;
}

static void operacoes_aleatorias(ArvoreBMais *a, int n_ops, int checar_a_cada)
{
    for (int op = 1; op <= n_ops; op++) {
        int k = (int)(rnd() % ESPACO), tipo = (int)(rnd() % 100);
        if (tipo < 45) {
            int64_t v = (int64_t)(rnd() % 1000000);
            int r = bmais_inserir(a, chave_de(k), v);
            CHECK(r == (presente[k] ? 1 : 0), "inserir: retorno");
            if (!presente[k]) { presente[k] = 1; valor[k] = v; }
        } else if (tipo < 75) {
            int r = bmais_remover(a, chave_de(k));
            CHECK(r == presente[k], "remover: retorno");
            presente[k] = 0;
        } else {
            int64_t p = -1;
            CHECK(bmais_buscar(a, chave_de(k), &p) == presente[k] && (!presente[k] || p == valor[k]), "buscar");
        }
        if (op % checar_a_cada == 0) conferir(a, "aleatorio");
    }
}

int main(void)
{
    printf("Arvore B+: pagina=%d bytes, no=%zu bytes, ordem=%d chaves/no (%d filhos)\n",
           PAGINA_BYTES, sizeof(NoBMais), BMAIS_MAX_CHAVES, BMAIS_MAX_FILHOS);
#if PAGINA_BYTES == 4096
    CHECK(BMAIS_MAX_CHAVES == 255 && BMAIS_MAX_FILHOS == 256, "ordem 255 para pagina de 4 KB");
    CHECK(sizeof(void *) != 8 || sizeof(NoBMais) == 4096, "no ocupa exatamente 1 pagina (64 bits)");
#endif
    ArvoreBMais a;

    /* 1) mistura aleatoria de insercoes/remocoes/buscas */
    bmais_iniciar(&a); limpar_modelo();
    CHECK(bmais_validar(&a) == 0 && !bmais_buscar(&a, 5, NULL) && !bmais_remover(&a, 5), "arvore vazia");
    operacoes_aleatorias(&a, 60000, 2500);
    conferir(&a, "apos mistura"); bmais_liberar(&a);

    /* 2) sequencial crescente, decrescente e remocao total */
    for (int sentido = 0; sentido < 2; sentido++) {
        bmais_iniciar(&a); limpar_modelo();
        for (int i = 0; i < ESPACO; i++) {
            int k = sentido ? ESPACO - 1 - i : i;
            CHECK(bmais_inserir(&a, chave_de(k), k * 10) == 0, "inserir sequencial");
            presente[k] = 1; valor[k] = k * 10;
        }
        conferir(&a, "sequencial");
        BMaisStats s; bmais_estatisticas(&a, &s);
        printf("  insercao %s: altura=%d folhas=%zu internos=%zu ocupacao das folhas=%.0f%%\n",
               sentido ? "decrescente" : "crescente  ", s.altura, s.n_folhas, s.n_internos, s.ocupacao_folhas * 100);
        for (int i = 0; i < ESPACO; i++) {
            int k = (int)((i * 2654435761u) % ESPACO);     /* permutacao: ESPACO nao e multiplo desse primo */
            if (presente[k]) { CHECK(bmais_remover(&a, chave_de(k)) == 1, "remover tudo"); presente[k] = 0; }
        }
        for (int k = 0; k < ESPACO; k++) if (presente[k]) { bmais_remover(&a, chave_de(k)); presente[k] = 0; }
        conferir(&a, "esvaziada");
        CHECK(a.n_chaves == 0, "arvore sem chaves");
        for (int k = 0; k < 500; k++) { bmais_inserir(&a, chave_de(k), k); presente[k] = 1; valor[k] = k; }
        conferir(&a, "reuso apos esvaziar");
        bmais_liberar(&a);
    }

    /* 3) carga em massa em varios tamanhos, depois operacoes normais sobre a arvore carregada */
    size_t tamanhos[] = { 0, 1, 2, 3, BMAIS_MAX_CHAVES - 1, BMAIS_MAX_CHAVES, BMAIS_MAX_CHAVES + 1,
                          2 * BMAIS_MAX_CHAVES, 2 * BMAIS_MAX_CHAVES + 1, 10 * BMAIS_MAX_CHAVES + 3,
                          (size_t)BMAIS_MAX_FILHOS * BMAIS_MAX_CHAVES + 7, 3900 };
    for (size_t t = 0; t < sizeof tamanhos / sizeof *tamanhos; t++) {
        size_t n = tamanhos[t] > ESPACO ? ESPACO : tamanhos[t];
        static int64_t ch[ESPACO], ps[ESPACO];
        limpar_modelo();
        for (size_t i = 0; i < n; i++) { int k = (int)(i * ESPACO / (n ? n : 1)); ch[i] = chave_de(k); ps[i] = (int64_t)i * 3 + 1; presente[k] = 1; valor[k] = ps[i]; }
        bmais_iniciar(&a);
        CHECK(bmais_carga_ordenada(&a, ch, ps, n) == 0, "carga em massa");
        conferir(&a, "carga em massa");
        BMaisStats s; bmais_estatisticas(&a, &s);
        if (n > 0) CHECK(s.ocupacao_folhas >= (double)n / (double)(n + BMAIS_MAX_CHAVES - 1) - 1e-9, "ocupacao minima da carga em massa");
        operacoes_aleatorias(&a, 6000, 3000);
        conferir(&a, "carga + operacoes");
        bmais_liberar(&a);
    }
    {   /* entradas invalidas */
        int64_t ch[3] = { 5, 5, 9 }, ps[3] = { 1, 2, 3 };
        bmais_iniciar(&a);
        CHECK(bmais_carga_ordenada(&a, ch, ps, 3) == -1, "rejeita chaves repetidas");
        ch[1] = 6;
        CHECK(bmais_carga_ordenada(&a, ch, ps, 3) == 0 && bmais_carga_ordenada(&a, ch, ps, 3) == -1, "rejeita carga em arvore nao vazia");
        bmais_liberar(&a);
    }
    printf("%ld verificacoes, %d falhas\n", verificacoes, falhas);
    return falhas != 0;
}
