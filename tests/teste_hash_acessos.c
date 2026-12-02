#include "hash_acessos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Acesso criar(int64_t evento, int64_t usuario) {
    Acesso a = {0};
    a.id_evento = evento; a.id_usuario = usuario; a.id_produto = 123;
    strcpy(a.data_hora, "2019-11-01 12:00:00"); strcpy(a.tipo, "view");
    strcpy(a.sessao, "teste"); a.status = 'A';
    return a;
}
static void conferir(HashAcessos *h, TabelaAcessos *t, int64_t id,
                     const int64_t *posicoes, size_t n) {
    ResultadoHash a = {0}, b = {0};
    assert(hash_busca_exaustiva(t, id, &a) == 0);
    assert(hash_consultar(h, t, id, &b) == 0);
    assert(hash_resultados_iguais(&a, &b));
    assert(b.quantidade == n);
    for (size_t i = 0; i < n; ++i) assert(b.posicoes[i] == posicoes[i]);
    hash_resultado_liberar(&a); hash_resultado_liberar(&b);
}
int main(void) {
    const char *dir = "teste_dados_hash";
    assert(acesso_criar_diretorio(dir) == 0);
    FILE *f = fopen("teste_dados_hash/acessos.bin", "wb"); assert(f);
    int64_t u = 123, v = u + HASH_BALDES, w = v + HASH_BALDES;
    assert(hash_funcao(u, HASH_BALDES) == hash_funcao(v, HASH_BALDES));
    Acesso a[] = {criar(10,u), criar(20,v), criar(30,u), criar(40,w), criar(50,0)};
    for (size_t i = 0; i < sizeof a / sizeof a[0]; ++i) assert(!acesso_gravar(f,&a[i]));
    assert(!fclose(f)); remove("teste_dados_hash/acessos.idx");
    TabelaAcessos t; HashAcessos h = {0};
    assert(!acesso_abrir(&t,dir)); assert(!hash_criar(&h,&t));
    assert(h.registros == 5 && h.usuarios == 4 && h.colisoes == 2 && h.maior_cadeia == 3);
    conferir(&h,&t,u,(int64_t[]){0,2},2); conferir(&h,&t,v,(int64_t[]){1},1);
    conferir(&h,&t,w,(int64_t[]){3},1); conferir(&h,&t,0,(int64_t[]){4},1);
    conferir(&h,&t,w+HASH_BALDES,NULL,0); /* ausente no mesmo balde */
    Acesso novo = criar(15,u);
    assert(!acesso_inserir(&t,&novo)); assert(!hash_criar(&h,&t));
    conferir(&h,&t,u,(int64_t[]){0,1,3},3); conferir(&h,&t,v,(int64_t[]){2},1);
    assert(acesso_inserir(&t,&novo) == 1); /* duplicata nao altera arquivo */
    assert(!acesso_remover(&t,20)); assert(!hash_criar(&h,&t));
    conferir(&h,&t,v,NULL,0); conferir(&h,&t,u,(int64_t[]){0,1,2},3);
    conferir(&h,&t,w,(int64_t[]){3},1);
    assert(acesso_remover(&t,999) == 1);
    for (int64_t id = 10; id <= 50; id += 10) if (id != 20) assert(!acesso_remover(&t,id));
    assert(!acesso_remover(&t,15)); assert(!hash_criar(&h,&t));
    assert(h.registros == 0 && h.usuarios == 0); conferir(&h,&t,u,NULL,0);
    hash_liberar(&h); hash_liberar(&h); acesso_fechar(&t);
    remove("teste_dados_hash/acessos.bin"); remove("teste_dados_hash/acessos.idx");
    puts("OK: hash (colisoes, repeticoes, ausentes, insercao/remocao, deslocamentos e arquivo vazio).");
    return 0;
}
