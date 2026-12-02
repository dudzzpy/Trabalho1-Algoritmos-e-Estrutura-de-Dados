#define _POSIX_C_SOURCE 200809L
#include "experimentos_hash.h"
#include <inttypes.h>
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

/* Inclui a liberacao do indice anterior, quando houver. */
static int criar_medido(HashAcessos *h, TabelaAcessos *t, double *ms) {
    double inicio = hash_agora_ms();
    int r = hash_criar(h, t);
    *ms = hash_agora_ms() - inicio;
    if (r) puts("Falha ao criar hash. Indice indisponivel.");
    return r;
}

int hash_criar_cronometrado(HashAcessos *h, TabelaAcessos *t, double *ms) {
    int recriacao = h->baldes != NULL;
    int r = criar_medido(h, t, ms);
    if (!r) printf("Hash %s: %.6f ms | %zu registros | %zu usuarios.\n",
                   recriacao ? "recriada" : "criada", *ms, h->registros, h->usuarios);
    return r;
}

/* Mesma consulta pelos dois metodos. Impressao e validacao fora do tempo. */
void hash_comparar_usuario(HashAcessos *h, TabelaAcessos *t, int64_t id) {
    if (!h->baldes) { puts("Crie a hash primeiro (opcao 9)."); return; }
    ResultadoHash ex = {0}, ha = {0};
    double inicio = hash_agora_ms();
    int r = hash_busca_exaustiva(t, id, &ex);
    double tex = hash_agora_ms() - inicio;
    inicio = hash_agora_ms();
    int rh = hash_consultar(h, t, id, &ha);
    double tha = hash_agora_ms() - inicio;

    if (r || rh || !hash_resultados_iguais(&ex, &ha)) {
        printf("ERRO: leitura ou resultados divergentes para usuario %" PRId64 "\n", id);
    } else {
        printf("\nUsuario: %" PRId64 " | Acessos encontrados: %zu\n", id, ha.quantidade);
        printf("Busca exaustiva: %.6f ms\nBusca hash:      %.6f ms\n", tex, tha);
        printf("Balde: %zu\n", hash_funcao(id, h->capacidade));
        if (ha.quantidade) {
            puts("");
            for (size_t i = 0; i < ha.quantidade && i < HASH_EXEMPLOS; ++i) {
                const Acesso *a = &ha.exemplos[i];
                printf("Posicao %" PRId64 ", ID=%" PRId64 " | %s | %-16s | Produto=%" PRId64 "\n",
                       ha.posicoes[i], a->id_evento, a->data_hora, a->tipo, a->id_produto);
            }
            if (ha.quantidade > HASH_EXEMPLOS)
                printf("\nExibindo os %d primeiros de %zu acessos.\n", HASH_EXEMPLOS, ha.quantidade);
        }
    }
    hash_resultado_liberar(&ex);
    hash_resultado_liberar(&ha);
}

/* Copia isolada: nunca modifica os dados de trabalho do usuario. */
static int copiar_dados(TabelaAcessos *t, const char *destino) {
    FILE *in = fopen(t->dados, "rb"), *out = fopen(destino, "wb");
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

static int validar_usuario(HashAcessos *h, TabelaAcessos *t, int64_t id, size_t esperado) {
    ResultadoHash a = {0}, b = {0};
    int erro = hash_busca_exaustiva(t, id, &a) || hash_consultar(h, t, id, &b) ||
               !hash_resultados_iguais(&a, &b) || b.quantidade != esperado;
    hash_resultado_liberar(&a); hash_resultado_liberar(&b);
    return erro ? -1 : 0;
}

void hash_experimento_alteracoes(TabelaAcessos *original) {
    const char *dir = "experimento_hash_tmp";
    const char *dados = "experimento_hash_tmp/acessos.bin";
    const char *idx = "experimento_hash_tmp/acessos.idx";
    if (CRIAR_DIR(dir)) { puts("Nao foi possivel criar experimento_hash_tmp. Se existir de uma execucao anterior, confira antes de remover."); return; }
    TabelaAcessos t = {0}; HashAcessos h = {0};
    int erro = 1;
    if (copiar_dados(original, dados) || acesso_abrir(&t, dir)) goto fim;
    if (!t.quantidade) { puts("Experimento requer pelo menos um registro."); goto fim; }
    double criacao;
    if (criar_medido(&h, &t, &criacao)) goto fim;
    Acesso primeiro;
    if (acesso_ler(t.arquivo_dados, 0, &primeiro)) goto fim;
    const UsuarioHash *u = hash_buscar(&h, primeiro.id_usuario);
    if (!u) goto fim;
    size_t antes = u->quantidade;
    int64_t total = t.quantidade;
    puts("\nTeste de remocao e reinclusao (copia temporaria).");
    printf("Evento %" PRId64 " | Usuario %" PRId64 " | Acessos antes: %zu | Registros antes: %" PRId64 "\n",
           primeiro.id_evento, primeiro.id_usuario, antes, total);
    puts("Operacao  | Registros | Acessos | Dados + idx (ms) | Recriar hash (ms) | Validacao");
    puts("-------------------------------------------------------------------------------");
    for (int etapa = 0; etapa < 2; ++etapa) {
        double inicio = hash_agora_ms();
        int r = etapa == 0 ? acesso_remover(&t, primeiro.id_evento) : acesso_inserir(&t, &primeiro);
        double alteracao = hash_agora_ms() - inicio, reconstrucao;
        if (r || criar_medido(&h, &t, &reconstrucao)) goto fim;
        size_t esperado = etapa == 0 ? antes - 1 : antes;
        int ok = t.quantidade == total - (etapa == 0) &&
                 (acesso_buscar_indice(&t, primeiro.id_evento, NULL) >= 0) == (etapa == 1) &&
                 !validar_usuario(&h, &t, primeiro.id_usuario, esperado);
        /* Valida tambem outro usuario cujas posicoes podem ter mudado. */
        if (ok && t.quantidade) {
            Acesso a;
            if (acesso_ler(t.arquivo_dados, t.quantidade - 1, &a)) ok = 0;
            else {
                const UsuarioHash *outro = hash_buscar(&h, a.id_usuario);
                ok = outro && !validar_usuario(&h, &t, a.id_usuario, outro->quantidade);
            }
        }
        const UsuarioHash *atual = hash_buscar(&h, primeiro.id_usuario);
        printf("%-9s | %9" PRId64 " | %7zu | %16.6f | %17.6f | %s\n",
               etapa == 0 ? "Remocao" : "Inclusao", t.quantidade, atual ? atual->quantidade : 0,
               alteracao, reconstrucao, ok ? "OK" : "FALHOU");
        if (!ok) goto fim;
    }
    erro = 0;
fim:
    hash_liberar(&h); acesso_fechar(&t);
    remove(dados); remove(idx);
    remove("experimento_hash_tmp/acessos.bin.tmp");
    remove("experimento_hash_tmp/acessos.idx.tmp");
    if (REMOVER_DIR(dir)) puts("Aviso: nao foi possivel remover a pasta temporaria.");
    printf("Validacao final: %s. Arquivo original nao alterado.\n", erro ? "FALHOU" : "OK");
}
