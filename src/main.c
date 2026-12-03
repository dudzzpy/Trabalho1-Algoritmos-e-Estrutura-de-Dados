/*
 * main.c - Menu do arquivo de produtos (Parte 1) com o indice em memoria arvore B+ (Parte 2).
 * Uso: ./produtos [diretorio_dos_dados]   (padrao: data)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bmais_produtos.h"
#include "experimentos_bmais.h"
#include "tabela.h"

/* Arvore B+ em memoria; 'ativa' so depois de criada (opcao 10). Fica consistente com o arquivo
   nas inclusoes, remocoes e reorganizacoes feitas por este menu. */
typedef struct {
    ArvoreBMais arv;
    int ativa;
} IndiceMem;

static int ler_linha(const char *prompt, char *buf, size_t n)
{
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, (int)n, stdin)) return 0;
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

static long ler_numero(const char *prompt, long padrao)
{
    char linha[64];
    if (!ler_linha(prompt, linha, sizeof linha) || linha[0] == '\0') return padrao;
    return atol(linha);
}

static void resultado(Local onde, const Produto *p, long pos)
{
    if (onde == NAO_ENCONTRADO) printf("Produto NAO encontrado.\n");
    else produto_imprimir(p, pos, onde == NO_PRINCIPAL ? "principal" : "overflow");
}

static void buscar(TabelaProdutos *t, Metodo metodo)
{
    Produto p;
    long pos;
    int64_t chave = ler_numero("id_produto: ", -1);
    produto_leituras = indice_leituras = 0;
    Local onde = tabela_buscar(t, chave, metodo, &p, &pos);
    resultado(onde, &p, pos);
    printf("(leituras no arquivo de dados: %ld | no arquivo de indice: %ld)\n",
           produto_leituras, indice_leituras);
}

static void comparar(TabelaProdutos *t)
{
    Produto p;
    long pos;
    int64_t chave = ler_numero("id_produto: ", -1);
    const Metodo metodos[2] = { METODO_BINARIA, METODO_INDICE };
    const char *nomes[2] = { "busca binaria direta", "indice parcial     " };
    const int repeticoes = 1000;

    for (int m = 0; m < 2; m++) {
        produto_leituras = indice_leituras = 0;
        Local onde = tabela_buscar(t, chave, metodos[m], &p, &pos);
        long ld = produto_leituras, li = indice_leituras;
        clock_t ini = clock();
        for (int r = 0; r < repeticoes; r++) tabela_buscar(t, chave, metodos[m], &p, &pos);
        double us = 1e6 * (double)(clock() - ini) / CLOCKS_PER_SEC / repeticoes;
        printf("%s: %-14s leituras dados=%ld indice=%ld  (~%.1f us/busca)\n", nomes[m],
               onde == NAO_ENCONTRADO ? "nao encontrado" : onde == NO_PRINCIPAL ? "principal" : "overflow",
               ld, li, us);
    }
}

static void inserir(TabelaProdutos *t, IndiceMem *m)
{
    Produto p;
    char linha[128];
    memset(&p, 0, sizeof p);
    p.id = ler_numero("id_produto: ", -1);
    ler_linha("marca: ", linha, sizeof linha);
    snprintf(p.marca, sizeof p.marca, "%.*s", TAM_MARCA, linha);
    ler_linha("categoria: ", linha, sizeof linha);
    snprintf(p.categoria, sizeof p.categoria, "%.*s", TAM_CATEGORIA, linha);
    ler_linha("preco: ", linha, sizeof linha);
    p.preco = atof(linha);

    int64_t ns_arquivo = 0, ns_indice = 0;
    int r = m->ativa ? bmais_produtos_inserir(t, &m->arv, &p, &ns_arquivo, &ns_indice) : tabela_inserir(t, &p);
    switch (r) {
        case 0:  printf("Inserido no overflow (%ld/%d).\n", t->n_ovf, LIMITE_OVERFLOW); break;
        case 1:  printf("Inserido. Overflow cheio: arquivo reorganizado e indice reconstruido.\n"); break;
        case -1: printf("Ja existe um produto ativo com esse id.\n"); break;
        default: printf("Dados invalidos (id 0..%lld, preco 0..%.2f).\n", ID_MAXIMO, PRECO_MAXIMO);
    }
    if (m->ativa && (r == 0 || r == 1))
        printf("Arvore B+ %s em %.6f ms.\n", r == 1 ? "recriada" : "atualizada", (double)ns_indice / 1e6);
}

static void remover(TabelaProdutos *t, IndiceMem *m)
{
    int64_t id = ler_numero("id_produto: ", -1);
    int64_t ns_arquivo = 0, ns_indice = 0;
    int r = m->ativa ? bmais_produtos_remover(t, &m->arv, id, &ns_arquivo, &ns_indice) : tabela_remover(t, id);
    printf(r ? "Removido (logicamente).\n" : "Produto nao encontrado.\n");
    if (m->ativa && r) printf("Arvore B+ atualizada em %.6f ms.\n", (double)ns_indice / 1e6);
}

/* A reorganizacao muda todas as posicoes do arquivo: a B+ ativa e recriada. */
static void reorganizar(TabelaProdutos *t, IndiceMem *m)
{
    if (tabela_reorganizar(t) != 0) { printf("Erro na reorganizacao.\n"); return; }
    printf("Reorganizado; indice reconstruido.\n");
    if (m->ativa) {
        double ms;
        if (bmais_criar_cronometrado(&m->arv, t, CARGA_ORDENADA, &ms)) m->ativa = 0;
    }
}

static void criar_bmais(TabelaProdutos *t, IndiceMem *m)
{
    char s[16];
    ler_linha("Modo de carga (1 = insercao chave a chave, 2 = carga ordenada) [1]: ", s, sizeof s);
    double ms;
    m->ativa = bmais_criar_cronometrado(&m->arv, t, strcmp(s, "2") == 0 ? CARGA_ORDENADA : CARGA_POR_INSERCAO, &ms) == 0;
}

static void consultar_bmais(TabelaProdutos *t, IndiceMem *m)
{
    if (!m->ativa) { printf("Crie a arvore B+ primeiro (opcao 10).\n"); return; }
    long id = ler_numero("id_produto: ", -1);
    if (id < 0) { printf("ID invalido.\n"); return; }
    bmais_comparar_produto(&m->arv, t, id);
}

static void mostrar_folha(IndiceMem *m)
{
    if (!m->ativa) { printf("Crie a arvore B+ primeiro (opcao 10).\n"); return; }
    long id = ler_numero("id_produto: ", -1);
    if (id < 0) { printf("ID invalido.\n"); return; }
    bmais_produtos_mostrar_folha(&m->arv, id);
}

static void mostrar_menu(void)
{
    printf("\n--- PRODUTOS DO E-COMMERCE ---\n"
           "1) Mostrar registros\n"
           "2) Busca binaria\n"
           "3) Busca por indice\n"
           "4) Comparar metodos\n"
           "5) Inserir\n"
           "6) Remover\n"
           "7) Reorganizar+reconstruir indice\n"
           "8) Mostrar overflow\n"
           "9) Informacoes\n"
           "\n--- ARVORE B+ EM MEMORIA ---\n"
           "10) Criar/recriar arvore B+\n"
           "11) Consultar produto (indice parcial x B+)\n"
           "12) Mostrar a folha da B+ que contem um id\n"
           "13) Testar remocao/inclusao e atualizacao da B+\n"
           "M) Mostrar menu\n"
           "0) Sair\n");
}

static void informacoes(TabelaProdutos *t, const IndiceMem *m)
{
    const CabecalhoIndice *c = &t->indice.cab;
    printf("registro: %d bytes | principal: %ld registros | overflow: %ld/%d\n",
           TAM_REGISTRO, t->n_dados, t->n_ovf, LIMITE_OVERFLOW);
    printf("indice: K=%lld (nivel 1: %lld entradas) | M=%lld (nivel 2: %lld entradas)\n",
           (long long)c->k, (long long)c->n_nivel1, (long long)c->m, (long long)c->n_nivel2);
    printf("indice %s\n", t->indice_veio_do_arquivo ? "carregado de produtos.idx"
                                                   : "reconstruido ao abrir");
    printf("categoria comprimida: codigo de %d byte (registro de %d bytes, era %d) | dicionario: %d categorias\n",
           TAM_CATEGORIA_COD, TAM_REGISTRO, TAM_REGISTRO_LEGADO, produto_dicionario()->n);
    if (m->ativa) {
        BMaisStats st;
        bmais_estatisticas(&m->arv, &st);
        printf("arvore B+: %zu chaves | pagina %d bytes, ordem %d | altura %d | %zu folhas + %zu nos internos\n",
               st.n_chaves, PAGINA_BYTES, BMAIS_MAX_CHAVES, st.altura, st.n_folhas, st.n_internos);
    } else printf("arvore B+: nao criada\n");
}

int main(int argc, char *argv[])
{
    const char *dir = argc > 1 ? argv[1] : "data";
    TabelaProdutos t;
    if (tabela_abrir(&t, dir) != 0) {
        fprintf(stderr, "Nao foi possivel abrir %s/produtos.bin (gere com ./gerar_produtos).\n", dir);
        return 1;
    }
    IndiceMem m = {{0}, 0};
    informacoes(&t, &m);
    mostrar_menu();

    for (;;) {
        char op[16];
        if (!ler_linha("\nOpcao (M = menu): ", op, sizeof op)) break;     /* fim da entrada */
        if (strcmp(op, "M") == 0 || strcmp(op, "m") == 0) {
            mostrar_menu();
            printf("Arvore B+: %s\n", m.ativa ? "ativa" : "nao criada");
            continue;
        }
        char *fim;
        long opcao = strtol(op, &fim, 10);
        if (!*op || *fim) opcao = -1;
        switch (opcao) {
            case 1: { long ini = ler_numero("a partir do registro [0]: ", 0);
                      long qtd = ler_numero("quantidade [10, 0 = todos]: ", 10);
                      tabela_mostrar(&t, ini, qtd); break; }
            case 2: buscar(&t, METODO_BINARIA); break;
            case 3: buscar(&t, METODO_INDICE); break;
            case 4: comparar(&t); break;
            case 5: inserir(&t, &m); break;
            case 6: remover(&t, &m); break;
            case 7: reorganizar(&t, &m); break;
            case 8: tabela_mostrar_overflow(&t); break;
            case 9: informacoes(&t, &m); break;
            case 10: criar_bmais(&t, &m); break;
            case 11: consultar_bmais(&t, &m); break;
            case 12: mostrar_folha(&m); break;
            case 13: bmais_experimento_alteracoes(&t); break;
            case 0: bmais_liberar(&m.arv); tabela_fechar(&t); printf("Indice gravado em %s. Ate logo.\n", t.caminho_idx); return 0;
            default: printf("Opcao invalida.\n");
        }
    }
    bmais_liberar(&m.arv);
    tabela_fechar(&t);
    return 0;
}
