/* Teste da compressao da categoria: dicionario, registro de 54 bytes, ida e volta sem perdas,
   categoria vazia (codigo 0), persistencia, dicionario cheio e recusa do formato antigo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include "tabela.h"

static int falhas = 0;
static long verificacoes = 0;
#define CHECK(c, m) do { verificacoes++; if (!(c)) { falhas++; printf("FALHA: %s (linha %d)\n", m, __LINE__); } } while (0)

static Produto criar(int64_t id, const char *categoria)
{
    Produto p; memset(&p, 0, sizeof p);
    p.id = id; p.preco = 10.5 + (double)(id % 100); p.status = STATUS_ATIVO;
    snprintf(p.marca, sizeof p.marca, "marca%lld", (long long)(id % 7));
    snprintf(p.categoria, sizeof p.categoria, "%s", categoria);
    return p;
}

static void criar_dir(const char *d) {
#ifdef _WIN32
    _mkdir(d);
#else
    mkdir(d, 0775);
#endif
}

int main(void)
{
    CHECK(TAM_REGISTRO == 54 && TAM_REGISTRO_LEGADO == 93, "registro: 93 -> 54 bytes");
    CHECK(TAM_REGISTRO == TAM_ID + TAM_MARCA + TAM_CATEGORIA_COD + TAM_PRECO + TAM_STATUS + 1, "soma dos campos = 54");

    /* ---- dicionario puro ---- */
    Dicionario d;
    dic_iniciar(&d);
    CHECK(dic_codigo(&d, "", 1) == 0 && d.n == 0, "categoria vazia = codigo 0 (nao ocupa entrada)");
    CHECK(dic_codigo(&d, "electronics.audio", 0) == -1, "desconhecida sem inserir => -1");
    CHECK(dic_codigo(&d, "electronics.audio", 1) == 1 && d.alterado, "primeira categoria = codigo 1");
    CHECK(dic_codigo(&d, "computers.notebook", 1) == 2 && dic_codigo(&d, "electronics.audio", 1) == 1, "codigos estaveis");
    CHECK(strcmp(dic_texto(&d, 2), "computers.notebook") == 0 && strcmp(dic_texto(&d, 0), "") == 0, "decodificar");
    CHECK(dic_texto(&d, 3) == NULL && dic_texto(&d, 255) == NULL && dic_texto(&d, -1) == NULL, "codigo invalido => NULL");
    char longa[64]; memset(longa, 'x', 41); longa[41] = '\0';
    CHECK(dic_codigo(&d, longa, 1) == -1, "texto de 41 caracteres rejeitado");
    while (d.n < DIC_MAX_ENTRADAS) { char t[24]; snprintf(t, sizeof t, "cat%d", d.n); dic_codigo(&d, t, 1); }
    CHECK(d.n == 255 && dic_codigo(&d, "estouro", 1) == -1 && dic_codigo(&d, "cat2", 1) == 3, "cheio (255): novas rejeitadas, existentes ok");

    const char *dir = "teste_dados_compressao";
    criar_dir(dir);
    char cam[300];
    snprintf(cam, sizeof cam, "%s/d.txt", dir);
    Dicionario e; dic_iniciar(&e); dic_codigo(&e, "a.b", 1); dic_codigo(&e, "com espaco.x", 1);
    CHECK(dic_salvar(&e, cam) == 0 && !e.alterado, "salvar");
    Dicionario g; dic_iniciar(&g);
    CHECK(dic_carregar(&g, cam) == 0 && g.n == 2 && strcmp(g.texto[1], "com espaco.x") == 0, "carregar (inclusive texto com espaco)");
    CHECK(dic_carregar(&g, "teste_dados_compressao/nao_existe.txt") == 1, "arquivo inexistente => 1");
    FILE *f = fopen(cam, "w"); fputs("LIXO\n1 a\n", f); fclose(f);
    CHECK(dic_carregar(&g, cam) == -1 && g.n == 2, "cabecalho invalido => -1, dicionario intacto");
    f = fopen(cam, "w"); fputs("PRDIC01\n1 a\n3 c\n", f); fclose(f);
    CHECK(dic_carregar(&g, cam) == -1, "codigos fora de sequencia => invalido");
    f = fopen(cam, "w"); fputs("PRDIC01\n", f); fclose(f);
    CHECK(dic_carregar(&g, cam) == 0 && g.n == 0, "dicionario vazio e valido");

    /* ---- arquivo de produtos: 54 bytes/registro, categorias e categoria vazia ---- */
    const char *cats[] = { "electronics.smartphone", "", "computers.notebook", "appliances.environment.air_conditioner", "", "nova.categoria" };
    char limpar[300];
    const char *lixo[] = { "produtos.bin", "produtos.dic", "produtos.idx", "produtos.ovf" };
    for (int i = 0; i < 4; i++) { snprintf(limpar, sizeof limpar, "%s/%s", dir, lixo[i]); remove(limpar); }
    CHECK(produto_dicionario_novo(dir) == 0, "dicionario novo");
    snprintf(cam, sizeof cam, "%s/produtos.bin", dir);
    f = fopen(cam, "wb");
    for (int i = 0; i < 30; i++) { Produto p = criar(100 + i, cats[i % 6]); CHECK(produto_gravar_seq(f, &p) == 0, "gravar"); }
    fclose(f);
    CHECK(produto_dicionario()->n == 4, "4 categorias nao vazias no dicionario");
    f = fopen(cam, "rb"); fseek(f, 0, SEEK_END); long tam = ftell(f);
    CHECK(tam == 30 * 54, "arquivo = 30 registros x 54 bytes");
    unsigned char b[TAM_REGISTRO];
    fseek(f, 1 * 54, SEEK_SET); CHECK(fread(b, 1, 54, f) == 54 && b[40] == 0 && b[53] == '\n', "categoria vazia gravada como codigo 0");
    fseek(f, 0, SEEK_SET); CHECK(fread(b, 1, 54, f) == 54 && b[40] == 1, "primeira categoria gravada como codigo 1");
    fclose(f);

    produto_dicionario_abrir("teste_dados_compressao/pasta_sem_dic");   /* esquece o estado em memoria */
    CHECK(produto_dicionario()->n == 0, "estado em memoria reiniciado");
    CHECK(produto_dicionario_abrir(dir) == 0 && produto_dicionario()->n == 4, "dicionario recarregado do produtos.dic");
    TabelaProdutos t;
    CHECK(tabela_abrir(&t, dir) == 0 && t.n_dados == 30, "tabela_abrir carrega o dicionario");
    for (int i = 0; i < 30; i++) {
        Produto p; long pos;
        CHECK(tabela_buscar(&t, 100 + i, METODO_BINARIA, &p, &pos) == NO_PRINCIPAL && strcmp(p.categoria, cats[i % 6]) == 0 &&
              p.preco == 10.5 + (double)((100 + i) % 100), "leitura sem perdas (busca binaria)");
        CHECK(tabela_buscar(&t, 100 + i, METODO_INDICE, &p, &pos) == NO_PRINCIPAL && strcmp(p.categoria, cats[i % 6]) == 0, "leitura sem perdas (indice)");
    }
    /* categoria nova pelo menu (insercao) e persistida na hora; reorganizar preserva tudo */
    Produto novo = criar(5000, "categoria.inedita");
    CHECK(tabela_inserir(&t, &novo) == 0, "inserir com categoria nova");
    Dicionario lido; dic_iniciar(&lido);
    snprintf(cam, sizeof cam, "%s/produtos.dic", dir);
    CHECK(dic_carregar(&lido, cam) == 0 && dic_codigo(&lido, "categoria.inedita", 0) == 5, "categoria nova ja esta no produtos.dic");
    CHECK(tabela_reorganizar(&t) == 0, "reorganizar");
    { Produto p; long pos; CHECK(tabela_buscar(&t, 5000, METODO_INDICE, &p, &pos) == NO_PRINCIPAL && strcmp(p.categoria, "categoria.inedita") == 0, "categoria preservada na reorganizacao"); }
    tabela_fechar(&t);

    /* codigo ausente do dicionario => registro ilegivel (nao inventa categoria) */
    snprintf(cam, sizeof cam, "%s/produtos.bin", dir);
    f = fopen(cam, "r+b"); fseek(f, 40, SEEK_SET); fputc(200, f); fclose(f);
    f = fopen(cam, "rb"); { Produto p; CHECK(produto_ler(f, 0, &p) == -1, "codigo invalido => erro"); } fclose(f);

    /* dicionario cheio: a 256a categoria distinta nao e gravada (e o erro e detectado) */
    for (int i = 0; i < 4; i++) { snprintf(limpar, sizeof limpar, "%s/%s", dir, lixo[i]); remove(limpar); }
    produto_dicionario_novo(dir);
    snprintf(cam, sizeof cam, "%s/produtos.bin", dir);
    f = fopen(cam, "wb");
    int gravadas = 0;
    for (int i = 0; i < 256; i++) { char c[24]; snprintf(c, sizeof c, "categoria%03d", i); Produto p = criar(1 + i, c); gravadas += produto_gravar_seq(f, &p) == 0; }
    fclose(f);
    CHECK(gravadas == 255, "255 categorias distintas gravadas e a 256a recusada");

    /* formato antigo (93 bytes/registro) e recusado com mensagem */
    f = fopen(cam, "wb"); for (int i = 0; i < 10; i++) { char r[93]; memset(r, ' ', 93); r[92] = '\n'; fwrite(r, 1, 93, f); } fclose(f);
    CHECK(tabela_abrir(&t, dir) != 0, "formato antigo (93 bytes) e recusado");

    printf("%ld verificacoes, %d falhas\n", verificacoes, falhas);
    return falhas != 0;
}
