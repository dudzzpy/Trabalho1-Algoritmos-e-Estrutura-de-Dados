#include "produto.h"
#include <stdlib.h>
#include <string.h>

long produto_leituras = 0;

/* ---- dicionario de categorias (compressao) ---- */
static Dicionario g_dic;
static int g_dic_pronto = 0;
static char g_dic_caminho[520] = "";

static Dicionario *dic(void)
{
    if (!g_dic_pronto) { dic_iniciar(&g_dic); g_dic_pronto = 1; }
    return &g_dic;
}

const Dicionario *produto_dicionario(void) { return dic(); }

static int definir_caminho_dic(const char *dir)
{
    int n = dir ? snprintf(g_dic_caminho, sizeof g_dic_caminho, "%s/produtos.dic", dir) : -1;
    if (n < 0 || (size_t)n >= sizeof g_dic_caminho) { g_dic_caminho[0] = '\0'; return -1; }
    return 0;
}

int produto_dicionario_novo(const char *dir)
{
    dic_iniciar(&g_dic);
    g_dic_pronto = 1;
    return definir_caminho_dic(dir);
}

int produto_dicionario_abrir(const char *dir)
{
    if (produto_dicionario_novo(dir) != 0) return -1;
    return dic_carregar(&g_dic, g_dic_caminho);      /* 0 ok, 1 nao existia (fica vazio), -1 invalido */
}

int produto_dicionario_salvar(void)
{
    return g_dic_caminho[0] ? dic_salvar(dic(), g_dic_caminho) : -1;
}

static void copiar_preenchendo(char *dst, size_t n, const char *src)
{
    size_t len = strlen(src);
    if (len > n) len = n;
    memcpy(dst, src, len);
    memset(dst + len, ' ', n - len);
}

static void copiar_sem_espacos_finais(char *dst, const char *src, size_t n)
{
    memcpy(dst, src, n);
    dst[n] = '\0';
    while (n > 0 && dst[n - 1] == ' ') dst[--n] = '\0';
}

int produto_valido(const Produto *p)
{
    return p->id >= 0 && p->id <= ID_MAXIMO &&
           p->preco >= 0.0 && p->preco <= PRECO_MAXIMO;
}

int produto_codificar(const Produto *p, char buf[TAM_REGISTRO])
{
    char tmp[64];
    char *cur = buf;

    Dicionario *d = dic();
    int codigo = dic_codigo(d, p->categoria, 1);      /* categoria nova ganha o proximo codigo */
    if (codigo < 0) return -1;
    if (d->alterado && g_dic_caminho[0] && dic_salvar(d, g_dic_caminho) != 0) return -1;

    snprintf(tmp, sizeof tmp, "%0*lld", TAM_ID, (long long)p->id);
    memcpy(cur, tmp, TAM_ID);                        cur += TAM_ID;
    copiar_preenchendo(cur, TAM_MARCA, p->marca);    cur += TAM_MARCA;
    *cur++ = (char)codigo;                           /* categoria: codigo de 1 byte */
    snprintf(tmp, sizeof tmp, "%0*.2f", TAM_PRECO, p->preco);
    memcpy(cur, tmp, TAM_PRECO);                     cur += TAM_PRECO;
    *cur++ = p->status;
    *cur   = '\n';
    return 0;
}

int produto_decodificar(const char buf[TAM_REGISTRO], Produto *p)
{
    char tmp[TAM_ID + 1 > TAM_PRECO + 1 ? TAM_ID + 1 : TAM_PRECO + 1];
    const char *cur = buf;

    if (buf[TAM_REGISTRO - 1] != '\n') return -1;    /* registro corrompido */

    memcpy(tmp, cur, TAM_ID); tmp[TAM_ID] = '\0'; cur += TAM_ID;
    p->id = strtoll(tmp, NULL, 10);
    copiar_sem_espacos_finais(p->marca, cur, TAM_MARCA);          cur += TAM_MARCA;
    const char *categoria = dic_texto(dic(), (unsigned char)*cur);   /* codigo -> texto */
    if (!categoria) return -1;                                       /* codigo ausente do dicionario */
    snprintf(p->categoria, sizeof p->categoria, "%s", categoria);
    cur += TAM_CATEGORIA_COD;
    memcpy(tmp, cur, TAM_PRECO); tmp[TAM_PRECO] = '\0'; cur += TAM_PRECO;
    p->preco  = strtod(tmp, NULL);
    p->status = *cur;
    return 0;
}

int produto_formato_valido(FILE *f, const char *caminho)
{
    if (fseek(f, 0, SEEK_END) != 0) return -1;
    long tam = ftell(f);
    if (tam < 0) return -1;
    if (tam % TAM_REGISTRO == 0) return 0;
    if (tam % TAM_REGISTRO_LEGADO == 0)
        fprintf(stderr, "%s esta no formato antigo (%d bytes por registro). "
                        "Execute converter_produtos para passar a %d bytes.\n",
                caminho, TAM_REGISTRO_LEGADO, TAM_REGISTRO);
    else
        fprintf(stderr, "%s tem tamanho invalido (%ld bytes nao e multiplo de %d).\n", caminho, tam, TAM_REGISTRO);
    return -1;
}

long produto_num_registros(FILE *f)
{
    if (fseek(f, 0, SEEK_END) != 0) return -1;
    long tam = ftell(f);
    return tam < 0 ? -1 : tam / TAM_REGISTRO;
}

int produto_posicionar(FILE *f, long pos)
{
    return fseek(f, pos * (long)TAM_REGISTRO, SEEK_SET);
}

int produto_ler_seq(FILE *f, Produto *p)
{
    char buf[TAM_REGISTRO];
    if (fread(buf, TAM_REGISTRO, 1, f) != 1) return -1;
    produto_leituras++;
    return produto_decodificar(buf, p);
}

int produto_ler(FILE *f, long pos, Produto *p)
{
    if (produto_posicionar(f, pos) != 0) return -1;
    return produto_ler_seq(f, p);
}

int produto_gravar_seq(FILE *f, const Produto *p)
{
    char buf[TAM_REGISTRO];
    if (produto_codificar(p, buf) != 0) return -1;
    return fwrite(buf, TAM_REGISTRO, 1, f) == 1 ? 0 : -1;
}

int produto_gravar(FILE *f, long pos, const Produto *p)
{
    if (produto_posicionar(f, pos) != 0) return -1;
    return produto_gravar_seq(f, p);
}

void produto_imprimir(const Produto *p, long pos, const char *origem)
{
    printf("[%s #%ld] id=%lld | marca=%-12s | categoria=%-28s | preco=%9.2f | %s\n",
           origem, pos, (long long)p->id, p->marca, p->categoria, p->preco,
           p->status == STATUS_ATIVO ? "ativo" : "REMOVIDO");
}
