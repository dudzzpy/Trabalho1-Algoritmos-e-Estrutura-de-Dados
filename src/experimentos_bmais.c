#define _POSIX_C_SOURCE 200809L
#include "experimentos_bmais.h"
#include "tempo.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define CRIAR_DIR(d) _mkdir(d)
#define REMOVER_DIR(d) _rmdir(d)
#else
#include <unistd.h>
#define CRIAR_DIR(d) mkdir(d, 0700)
#define REMOVER_DIR(d) rmdir(d)
#endif

static double ms(int64_t ns) { return (double)ns / 1e6; }

static void estatisticas(const ArvoreBMais *a, BMaisStats *s) { bmais_estatisticas(a, s); }

int bmais_criar_cronometrado(ArvoreBMais *a, TabelaProdutos *t, ModoCargaBMais modo, double *tempo_ms)
{
    int recriacao = a->raiz != NULL;
    int64_t ini = tempo_ns();
    int r = bmais_produtos_criar(t, a, modo);       /* inclui a liberacao da arvore anterior */
    *tempo_ms = ms(tempo_ns() - ini);
    if (r) { puts("Falha ao criar a arvore B+. Indice indisponivel."); return r; }
    BMaisStats s;
    estatisticas(a, &s);
    printf("Arvore B+ %s: %.6f ms | %zu chaves | modo: %s\n", recriacao ? "recriada" : "criada", *tempo_ms, s.n_chaves,
           modo == CARGA_ORDENADA ? "carga ordenada" : "insercao chave a chave");
    printf("Pagina %d bytes -> ordem %d chaves/no | altura %d | %zu folhas + %zu nos internos | folhas %.0f%% cheias | %.1f KB\n",
           PAGINA_BYTES, BMAIS_MAX_CHAVES, s.altura, s.n_folhas, s.n_internos, s.ocupacao_folhas * 100, (double)s.bytes / 1024);
    return 0;
}

/* Mesma consulta pelos dois metodos. Impressao e validacao fora do tempo. */
void bmais_comparar_produto(ArvoreBMais *a, TabelaProdutos *t, int64_t id)
{
    if (!a->raiz) { puts("Crie a arvore B+ primeiro (opcao 10)."); return; }
    enum { REP = 1000 };
    Produto pa, pb;
    long posa = -1, posb = -1;

    produto_leituras = indice_leituras = 0;
    Local la = tabela_buscar(t, id, METODO_INDICE, &pa, &posa);
    long ld_a = produto_leituras, li_a = indice_leituras;
    produto_leituras = indice_leituras = 0;
    Local lb = bmais_produtos_buscar(t, a, id, &pb, &posb);
    long ld_b = produto_leituras;

    int64_t ini = tempo_ns();
    for (int i = 0; i < REP; i++) tabela_buscar(t, id, METODO_INDICE, &pa, &posa);
    double t_parcial = ms(tempo_ns() - ini) / REP;
    ini = tempo_ns();
    for (int i = 0; i < REP; i++) bmais_produtos_buscar(t, a, id, &pb, &posb);
    double t_bmais = ms(tempo_ns() - ini) / REP;

    int igual = la == lb && (la == NAO_ENCONTRADO ||
                (posa == posb && pa.id == pb.id && pa.preco == pb.preco &&
                 strcmp(pa.marca, pb.marca) == 0 && strcmp(pa.categoria, pb.categoria) == 0));
    if (!igual) { printf("ERRO: indice parcial e B+ devolveram resultados diferentes para o id %" PRId64 "\n", id); return; }

    printf("\nProduto: %" PRId64 " | %s\n", id, la == NAO_ENCONTRADO ? "nao encontrado" :
           la == NO_PRINCIPAL ? "encontrado no arquivo principal" : "encontrado no overflow");
    printf("Indice parcial (arquivo): %.6f ms | leituras: %ld de dados + %ld de indice\n", t_parcial, ld_a, li_a);
    printf("Arvore B+ (memoria):      %.6f ms | leituras: %ld de dados\n", t_bmais, ld_b);
    printf("(media de %d execucoes; resultados identicos)\n", (int)REP);
    if (la != NAO_ENCONTRADO) { puts(""); produto_imprimir(&pb, posb, lb == NO_PRINCIPAL ? "principal" : "overflow"); }
}

/* ---------- experimento de alteracoes em copia isolada ---------- */

static int copiar_arquivo(const char *origem, const char *destino)
{
    FILE *in = fopen(origem, "rb"), *out = fopen(destino, "wb");
    int erro = !in || !out;
    char buf[8192];
    if (!erro) {
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, in)) > 0)
            if (fwrite(buf, 1, n, out) != n) { erro = 1; break; }
        if (ferror(in)) erro = 1;
    }
    if (in) fclose(in);
    if (out && fclose(out)) erro = 1;
    return erro ? -1 : 0;
}

static void diretorio_de(const char *caminho_arquivo, char *dir, size_t cap)
{
    snprintf(dir, cap, "%s", caminho_arquivo);
    char *b = strrchr(dir, '/');
#ifdef _WIN32
    char *c = strrchr(dir, '\\');
    if (c && (!b || c > b)) b = c;
#endif
    if (b) *b = '\0'; else snprintf(dir, cap, ".");
}

/* A arvore atualizada incrementalmente deve ser igual a uma reconstruida do zero e ao arquivo. */
static int validar(ArvoreBMais *atual, TabelaProdutos *t, int64_t id_alterado, int deve_existir, double *ms_recriar)
{
    ArvoreBMais nova = {0};
    int64_t ini = tempo_ns();
    int rc = bmais_produtos_criar(t, &nova, CARGA_POR_INSERCAO);
    *ms_recriar = ms(tempo_ns() - ini);
    Produto p, q;
    long pos;
    int ok = rc == 0 && bmais_validar(atual) == 0 && bmais_produtos_equivalentes(atual, &nova) &&
             (bmais_produtos_buscar(t, atual, id_alterado, &p, &pos) != NAO_ENCONTRADO) == deve_existir &&
             (tabela_buscar(t, id_alterado, METODO_BINARIA, &q, &pos) != NAO_ENCONTRADO) == deve_existir;
    bmais_liberar(&nova);
    return ok;
}

int bmais_experimento_alteracoes(TabelaProdutos *original)
{
    const char *tmp = "experimento_bmais_tmp";
    char orig_dir[300], tmp_dados[300], tmp_dic[300], orig_dic[340], c[340];
    diretorio_de(original->caminho_dados, orig_dir, sizeof orig_dir);
    snprintf(tmp_dados, sizeof tmp_dados, "%s/produtos.bin", tmp);
    snprintf(tmp_dic, sizeof tmp_dic, "%s/produtos.dic", tmp);
    snprintf(orig_dic, sizeof orig_dic, "%s/produtos.dic", orig_dir);

    if (CRIAR_DIR(tmp)) {
        puts("Nao foi possivel criar experimento_bmais_tmp. Se existir de uma execucao anterior, confira antes de remover.");
        return -1;
    }
    TabelaProdutos t = {0};
    ArvoreBMais a = {0};
    int erro = 1, aberta = 0;
    if (copiar_arquivo(original->caminho_dados, tmp_dados) || (copiar_arquivo(orig_dic, tmp_dic), tabela_abrir(&t, tmp))) goto fim;
    aberta = 1;
    if (t.n_dados < 3) { puts("Experimento requer pelo menos 3 registros."); goto fim; }

    double criacao;
    if (bmais_criar_cronometrado(&a, &t, CARGA_POR_INSERCAO, &criacao)) goto fim;

    /* alvo: um produto ativo no meio do arquivo */
    Produto alvo;
    long pos_alvo = t.n_dados / 2;
    while (pos_alvo < t.n_dados && (produto_ler(t.dados, pos_alvo, &alvo) || alvo.status != STATUS_ATIVO)) pos_alvo++;
    if (pos_alvo >= t.n_dados) goto fim;
    long total = t.n_dados;

    puts("\nTeste de remocao, inclusao e reorganizacao (copia temporaria).");
    printf("Produto %" PRId64 " | arquivo principal: %ld registros | overflow maximo: %d | B+ criada em %.6f ms\n",
           alvo.id, total, LIMITE_OVERFLOW, criacao);
    puts("Operacao                   | Arquivo (ms) | Atualizar B+ (ms) | Recriar B+ (ms) | Validacao");
    puts("---------------------------------------------------------------------------------------");

    int64_t na = 0, ni = 0;
    double recriar;
    int ok;

    /* 1) remocao logica */
    if (bmais_produtos_remover(&t, &a, alvo.id, &na, &ni) != 1) goto fim;
    ok = validar(&a, &t, alvo.id, 0, &recriar);
    printf("%-26s | %12.6f | %17.6f | %15.6f | %s\n", "Remocao (logica)", ms(na), ms(ni), recriar, ok ? "OK" : "FALHOU");
    if (!ok) goto fim;

    /* 2) inclusao do mesmo produto (vai para o overflow) */
    if (bmais_produtos_inserir(&t, &a, &alvo, &na, &ni) != 0) goto fim;
    ok = validar(&a, &t, alvo.id, 1, &recriar);
    printf("%-26s | %12.6f | %17.6f | %15.6f | %s\n", "Inclusao (overflow)", ms(na), ms(ni), recriar, ok ? "OK" : "FALHOU");
    if (!ok) goto fim;

    /* 3) inclusoes ate o overflow encher: o arquivo e reorganizado e a B+ reconstruida */
    Produto ultimo;
    if (produto_ler(t.dados, t.n_dados - 1, &ultimo)) goto fim;
    int disparou = 0;
    int64_t id_novo = 0, na_r = 0, ni_r = 0;
    for (int i = 0; i < LIMITE_OVERFLOW + 2 && !disparou; i++) {
        Produto p = alvo;
        p.id = ultimo.id + 1000 + i;
        id_novo = p.id;
        int r = bmais_produtos_inserir(&t, &a, &p, &na_r, &ni_r);
        if (r < 0) goto fim;
        disparou = r == 1;
    }
    ok = disparou && t.n_ovf == 0 && (size_t)t.n_dados == a.n_chaves && validar(&a, &t, id_novo, 1, &recriar);
    printf("%-26s | %12.6f | %17.6f | %15.6f | %s\n", "Inclusao que reorganiza", ms(na_r), ms(ni_r), recriar, ok ? "OK" : "FALHOU");
    if (!ok) goto fim;
    erro = 0;
fim:
    bmais_liberar(&a);
    if (aberta) tabela_fechar(&t);
    const char *lixo[] = { "produtos.bin", "produtos.idx", "produtos.ovf", "produtos.dic", "produtos.bin.tmp" };
    for (size_t i = 0; i < sizeof lixo / sizeof *lixo; i++) { snprintf(c, sizeof c, "%s/%s", tmp, lixo[i]); remove(c); }
    if (REMOVER_DIR(tmp)) puts("Aviso: nao foi possivel remover a pasta temporaria.");
    produto_dicionario_abrir(orig_dir);                /* a copia trocou o dicionario em memoria: restaura o original */
    printf("Validacao final: %s. Arquivo original nao alterado.\n", erro ? "FALHOU" : "OK");
    return erro ? -1 : 0;
}
