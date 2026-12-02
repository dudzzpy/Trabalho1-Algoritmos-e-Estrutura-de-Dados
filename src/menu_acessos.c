/* Programa independente: ./acessos <dir_dados> */
#include "acessos.h"
#include "experimentos_hash.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ler_texto(const char *titulo, char *dest, size_t cap) {
    printf("%s", titulo);
    if (!fgets(dest, (int)cap, stdin)) { dest[0] = '\0'; return; }
    size_t len = strcspn(dest, "\r\n");
    if (dest[len] != '\0') {
        dest[len] = '\0';
    } else {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) { }
    }
}
static int64_t pedir_id(const char *prompt) {
    char s[64], *fim;
    ler_texto(prompt, s, sizeof s);
    long long n = strtoll(s, &fim, 10);
    if (!*s || *fim || n <= 0 || n > AC_ID_MAX) return -1;
    return n;
}
/* consulta adicional como teste: contagem de compras do produto informado (varredura com 1 registro em RAM). */
static void contar_compras(TabelaAcessos *t) {
    int64_t id = pedir_id("ID do produto: ");
    if (id < 0) { puts("ID invalido."); return; }
    int64_t compras = 0;
    for (int64_t i = 0; i < t->quantidade; ++i) {
        Acesso a;
        if (acesso_ler(t->arquivo_dados, i, &a)) { puts("Falha de leitura."); return; }
        if (a.id_produto == id && strcmp(a.tipo, "purchase") == 0) ++compras;
    }
    printf("Total de compras do produto %" PRId64 ": %" PRId64 "\n", id, compras);
}
/*  consulta adicional como teste: evento mais frequente, sem carregar todos os acessos. */
static void evento_mais_frequente(TabelaAcessos *t) {
    const char *tipos[] = {"view", "cart", "purchase", "remove_from_cart", "outros"};
    int64_t cont[5] = {0};
    for (int64_t i = 0; i < t->quantidade; ++i) {
        Acesso a;
        if (acesso_ler(t->arquivo_dados, i, &a)) { puts("Falha de leitura."); return; }
        int j = 0;
        while (j < 4 && strcmp(tipos[j], a.tipo) != 0) ++j;
        ++cont[j];
    }
    int maior = 0;
    for (int i = 0; i < 5; ++i) {
        printf("%s: %" PRId64 "\n", tipos[i], cont[i]);
        if (cont[i] > cont[maior]) maior = i;
    }
    if (t->quantidade) printf("Mais frequente: %s (%" PRId64 " registros)\n", tipos[maior], cont[maior]);
}
static int inserir(TabelaAcessos *t) {
    Acesso a = {0};
    a.id_evento = pedir_id("ID novo do evento: ");
    a.id_produto = pedir_id("ID do produto: ");
    a.id_usuario = pedir_id("ID do usuario: ");
    if (a.id_evento <= 0 || a.id_produto <= 0 || a.id_usuario <= 0) { puts("IDs invalidos."); return 1; }
    ler_texto("Data (AAAA-MM-DD HH:MM:SS): ", a.data_hora, sizeof a.data_hora);
    ler_texto("Tipo (view/cart/purchase/remove_from_cart): ", a.tipo, sizeof a.tipo);
    ler_texto("Sessao: ", a.sessao, sizeof a.sessao);
    a.status = 'A';
    int r = acesso_inserir(t, &a);
    puts(r == 0 ? "Inserido. Dados ordenados e indice reconstruido." :
         r == 1 ? "Ja existe evento com este ID." : "Falha ao inserir.");
    return r;
}
/* A Parte I reescreve o arquivo; qualquer posicao antiga pode mudar.
   Recria apenas se a hash ja estava ativa. Em erro, descarta o indice. */
static void apos_alteracao(HashAcessos *h, TabelaAcessos *t, int r) {
    if (!h->baldes) return;
    if (r < 0) { hash_liberar(h); puts("Hash descartada por seguranca; confira os arquivos."); }
    else if (r == 0) { double ms; hash_criar_cronometrado(h, t, &ms); }
}
static void mostrar_menu(void) {
    printf("\n--- ACESSOS AO E-COMMERCE ---\n"
             "1. Mostrar primeiros registros\n"
             "2. Buscar evento por ID (binaria direta)\n"
             "3. Buscar evento por ID (indice parcial)\n"
             "4. Inserir evento\n"
             "5. Remover evento\n"
             "6. Contar compras de um produto\n"
             "7. Tipo de evento mais frequente\n"
             "8. Informacoes dos arquivos\n"
             "\n--- HASH POR USUARIO ---\n"
             "9. Criar/recriar indice hash em memoria\n"
             "10. Consultar usuario (exaustiva x hash)\n"
             "11. Consultar balde (de 0 a %u)\n"
             "12. Testar remocao/inclusao e recriacao da hash\n"
             "M. Mostrar menu\n"
             "0. Sair\n", HASH_BALDES - 1u);
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : "data";
    TabelaAcessos t;
    if (acesso_abrir(&t, dir)) {
        fprintf(stderr, "Nao foi possivel abrir %s/acessos.bin. Execute gerar_acessos primeiro.\n", dir);
        return 1;
    }
    printf("Registros: %" PRId64 " | Indice: %s\n", t.quantidade,
           t.indice_carregado ? "carregado do arquivo" : "reconstruido");
    HashAcessos h = {0};
    mostrar_menu();
    for (;;) {
        char opcao[32];
        ler_texto("\nOpcao (M = menu): ", opcao, sizeof opcao);
        if (feof(stdin) || strcmp(opcao, "0") == 0) break;
        if (strcmp(opcao, "M") == 0 || strcmp(opcao, "m") == 0) {
            mostrar_menu();
            printf("Hash: %s\n", h.baldes ? "ativa" : "nao criada");
        } else if (strcmp(opcao, "1") == 0) {
            int64_t limite = pedir_id("Quantidade para mostrar: ");
            if (limite <= 0) puts("Quantidade invalida.");
            else if (acesso_listar(&t, limite)) puts("Erro ao listar.");
        } else if (strcmp(opcao, "2") == 0 || strcmp(opcao, "3") == 0) {
            int64_t id = pedir_id("ID do evento: ");
            Acesso a;
            int64_t pos = strcmp(opcao, "2") == 0 ? acesso_buscar_binaria(&t, id, &a)
                                                   : acesso_buscar_indice(&t, id, &a);
            if (pos < 0) puts("Registro nao encontrado.");
            else { printf("Posicao: %" PRId64 "\n", pos); acesso_imprimir(&a); }
        } else if (strcmp(opcao, "4") == 0) {
            int r = inserir(&t);
            apos_alteracao(&h, &t, r);
        }
        else if (strcmp(opcao, "5") == 0) {
            int64_t id = pedir_id("ID a remover: ");
            int r = id < 0 ? 1 : acesso_remover(&t, id);
            puts(r == 0 ? "Removido. Dados ordenados e indice reconstruido." :
                 r == 1 ? "Registro nao encontrado." : "Falha ao remover.");
            apos_alteracao(&h, &t, r);
        } else if (strcmp(opcao, "6") == 0) contar_compras(&t);
        else if (strcmp(opcao, "7") == 0) evento_mais_frequente(&t);
        else if (strcmp(opcao, "8") == 0) {
            printf("%s: %" PRId64 " registros de %d bytes\n", t.dados, t.quantidade, AC_TAM_REGISTRO);
            printf("%s: K=%" PRId64 ", M=%" PRId64 ", nivel 1=%" PRId64 ", nivel 2=%" PRId64 "\n",
                   t.indice, t.cab.k, t.cab.m, t.cab.n_nivel1, t.cab.n_nivel2);
        } else if (strcmp(opcao, "9") == 0) {
            double ms; hash_criar_cronometrado(&h, &t, &ms);
        } else if (strcmp(opcao, "10") == 0) {
            char texto[64], *fim;
            ler_texto("ID do usuario: ", texto, sizeof texto);
            int64_t id = strtoll(texto, &fim, 10);
            if (!*texto || *fim || id < 0 || id > AC_ID_MAX) puts("ID invalido.");
            else hash_comparar_usuario(&h, &t, id);
        } else if (strcmp(opcao, "11") == 0) {
            if (!h.baldes) { puts("Crie a hash primeiro (opcao 9)."); continue; }
            char texto[64], *fim;
            ler_texto("Numero do balde: ", texto, sizeof texto);
            long long balde = strtoll(texto, &fim, 10);
            if (!*texto || fim == texto || *fim || balde < 0 || (uint64_t)balde >= h.capacidade)
                printf("Balde invalido. Informe um numero de 0 a %zu.\n", h.capacidade - 1);
            else hash_mostrar_balde(&h, (size_t)balde);
        } else if (strcmp(opcao, "12") == 0) hash_experimento_alteracoes(&t);
        else puts("Opcao invalida.");
    }
    hash_liberar(&h);
    acesso_fechar(&t);
    return 0;
}
