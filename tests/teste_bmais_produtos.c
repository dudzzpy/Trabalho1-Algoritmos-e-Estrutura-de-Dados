/* Teste de integracao: a arvore B+ acompanha produtos.bin e o overflow em todas as operacoes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include "bmais_produtos.h"
#include "experimentos_bmais.h"

#define N_PROD 1234
static int falhas = 0;
static long verificacoes = 0;
#define CHECK(c, m) do { verificacoes++; if (!(c)) { falhas++; if (falhas < 12) printf("FALHA: %s (linha %d)\n", m, __LINE__); } } while (0)

static uint64_t estado = 99991ull;
static uint64_t rnd(void) { estado ^= estado << 13; estado ^= estado >> 7; estado ^= estado << 17; return estado; }

static Produto novo_produto(int64_t id)
{
    Produto p; memset(&p, 0, sizeof p);
    p.id = id; p.preco = (double)(id % 1000) + 0.25; p.status = STATUS_ATIVO;
    snprintf(p.marca, sizeof p.marca, "marca%lld", (long long)(id % 17));
    snprintf(p.categoria, sizeof p.categoria, "cat.sub%lld", (long long)(id % 5));
    return p;
}

/* B+ e busca binaria no arquivo devem concordar para TODAS as chaves possiveis. */
static void conferir_produtos(TabelaProdutos *t, const ArvoreBMais *a, int64_t maximo, const char *fase)
{
    long achados = 0;
    CHECK(bmais_validar(a) == 0, "arvore B+ valida");
    for (int64_t id = 0; id <= maximo; id++) {
        Produto x, y; long px = -1, py = -1;
        Local lb = tabela_buscar(t, id, METODO_BINARIA, &x, &px);
        Local li = tabela_buscar(t, id, METODO_INDICE, &y, &py);
        Produto z; long pz = -1;
        Local lt = bmais_produtos_buscar(t, a, id, &z, &pz);
        CHECK(lb == li, "binaria e indice parcial concordam");
        CHECK(lt == lb, "B+ concorda com a busca binaria");
        if (lt != NAO_ENCONTRADO && lb != NAO_ENCONTRADO) {
            CHECK(pz == px && z.id == x.id && z.preco == x.preco && strcmp(z.marca, x.marca) == 0 &&
                  strcmp(z.categoria, x.categoria) == 0, "mesmo registro");
            achados++;
        }
    }
    CHECK((size_t)achados == a->n_chaves, "n de chaves da arvore = n de produtos ativos");
    (void)fase;
}

static int criar_dir(const char *d) {
#ifdef _WIN32
    return _mkdir(d) != 0 && errno != EEXIST;
#else
    return mkdir(d, 0775) != 0 && errno != EEXIST;
#endif
}

int main(void)
{
    const char *dp = "teste_dados_bmais_produtos";
    char caminho[300];
    if (criar_dir(dp)) return 1;
    const char *lixo[] = { "produtos.bin", "produtos.idx", "produtos.ovf", "produtos.dic" };
    for (int i = 0; i < 4; i++) { snprintf(caminho, sizeof caminho, "%s/%s", dp, lixo[i]); remove(caminho); }
    produto_dicionario_novo(dp);

    snprintf(caminho, sizeof caminho, "%s/produtos.bin", dp);
    FILE *f = fopen(caminho, "wb");
    for (int i = 0; i < N_PROD; i++) { Produto p = novo_produto(10 * i + 5); produto_gravar_seq(f, &p); }
    fclose(f);
    produto_dicionario_salvar();
    TabelaProdutos tp;
    CHECK(tabela_abrir(&tp, dp) == 0, "abrir produtos");
    int64_t maxid = 10 * N_PROD + 400;
    printf("Produtos + B+ (ordem %d, LIMITE_OVERFLOW=%d):\n", BMAIS_MAX_CHAVES, LIMITE_OVERFLOW);

    ArvoreBMais arv = {0};
    for (int modo = CARGA_POR_INSERCAO; modo <= CARGA_ORDENADA; modo++) {
        CHECK(bmais_produtos_criar(&tp, &arv, (ModoCargaBMais)modo) == 0, "construir B+");
        CHECK(arv.n_chaves == N_PROD, "B+ com todos os produtos");
        conferir_produtos(&tp, &arv, maxid, "construcao");
    }
    printf("  construcao (insercao e carga ordenada)          ok\n");

    int reorganizou = 0;
    for (int i = 0; i < LIMITE_OVERFLOW - 1; i++) {        /* ids nas lacunas, no inicio e depois do fim */
        int64_t id = i < 5 ? 1 + i : (i < 10 ? 10 * N_PROD + 100 + i : 10 * (int64_t)(rnd() % N_PROD) + 6 + (i % 3));
        Produto p = novo_produto(id);
        int r = bmais_produtos_inserir(&tp, &arv, &p, NULL, NULL);
        CHECK(r == 0 || r == -1, "inserir produto (ou duplicata de sorteio)");
    }
    CHECK(tp.n_ovf > 0, "ha registros no overflow");
    conferir_produtos(&tp, &arv, maxid, "overflow");
    printf("  apos insercoes no overflow (%ld no overflow)      ok\n", tp.n_ovf);

    Produto dup = novo_produto(15);
    CHECK(bmais_produtos_inserir(&tp, &arv, &dup, NULL, NULL) == -1, "duplicata rejeitada");
    Produto inv = novo_produto(-3);
    CHECK(bmais_produtos_inserir(&tp, &arv, &inv, NULL, NULL) == -2, "id invalido rejeitado");

    for (int i = 0; i < 40; i++) {                           /* remove do principal e do overflow */
        int64_t id = i < 8 ? 1 + i : 10 * (int64_t)(rnd() % N_PROD) + 5;
        bmais_produtos_remover(&tp, &arv, id, NULL, NULL);
    }
    CHECK(bmais_produtos_remover(&tp, &arv, 3, NULL, NULL) == 0, "remover duas vezes");
    conferir_produtos(&tp, &arv, maxid, "remocoes");
    printf("  apos remocoes logicas                            ok\n");

    for (int i = 0; i < 3 * LIMITE_OVERFLOW && !reorganizou; i++) {
        Produto p = novo_produto(20000 + i);
        int r = bmais_produtos_inserir(&tp, &arv, &p, NULL, NULL);
        CHECK(r == 0 || r == 1, "inserir ate reorganizar");
        reorganizou = r == 1;
    }
    CHECK(reorganizou && tp.n_ovf == 0, "reorganizacao automatica + arvore reconstruida");
    conferir_produtos(&tp, &arv, 20000 + 3 * LIMITE_OVERFLOW, "reorganizado");
    printf("  apos reorganizacao automatica (B+ reconstruida)  ok\n");
    bmais_liberar(&arv);
    tabela_fechar(&tp);


    /* reorganizacao manual (opcao 7 do menu): posicoes mudam e a B+ e recriada */
    {
        ArvoreBMais arv2 = {0};
        TabelaProdutos tq;
        CHECK(tabela_abrir(&tq, dp) == 0, "reabrir");
        CHECK(bmais_produtos_criar(&tq, &arv2, CARGA_ORDENADA) == 0, "B+ apos reabrir (dados reorganizados no fechamento)");
        for (int i = 0; i < 5; i++) { Produto p = novo_produto(30000 + i); CHECK(bmais_produtos_inserir(&tq, &arv2, &p, NULL, NULL) == 0, "inserir"); }
        CHECK(tabela_reorganizar(&tq) == 0 && bmais_produtos_criar(&tq, &arv2, CARGA_ORDENADA) == 0, "reorganizar manual + recriar B+");
        conferir_produtos(&tq, &arv2, 30010, "reorganizacao manual");
        printf("  reorganizacao manual + B+ recriada               ok\n");

        /* mostrar_folha nao deve falhar; experimento de alteracoes valida e nao toca nos originais */
        bmais_produtos_mostrar_folha(&arv2, 55);
        const Dicionario *dd = produto_dicionario();
        int n_antes = dd->n; long dados_antes = tq.n_dados;
        CHECK(bmais_experimento_alteracoes(&tq) == 0, "experimento de alteracoes valida");
        CHECK(produto_dicionario()->n == n_antes && tq.n_dados == dados_antes, "experimento nao alterou o original");
        conferir_produtos(&tq, &arv2, 30010, "apos experimento");
        bmais_liberar(&arv2);
        tabela_fechar(&tq);
    }

    printf("%ld verificacoes, %d falhas\n", verificacoes, falhas);
    return falhas != 0;
}
