/*
 * converter_produtos.c - Converte produtos.bin do formato antigo (93 bytes/registro, categoria em
 *                        texto de 40 bytes) para o formato comprimido (54 bytes/registro, categoria
 *                        como codigo de 1 byte + dicionario produtos.dic).
 *
 * Uso: ./converter_produtos <diretorio_dos_dados>
 *
 * Passos: le o arquivo antigo registro a registro (sem carregar tudo na RAM), grava o novo, CONFERE
 * campo a campo se nada se perdeu (inclusive registros removidos, status 'R'), guarda o antigo como
 * produtos_93bytes.bak, instala o novo e reconstroi produtos.idx. Se houver um produtos.ovf antigo
 * nao vazio, ele tambem e convertido.
 */
#include "indice.h"
#include "produto.h"
#include <stdlib.h>
#include <string.h>

enum { L_ID = 0, L_MARCA = 10, L_CATEGORIA = 40, L_PRECO = 80, L_STATUS = 91, L_FIM = 92 };

static void texto(char *dest, const char *origem, int largura)
{
    while (largura > 0 && origem[largura - 1] == ' ') largura--;
    memcpy(dest, origem, (size_t)largura);
    dest[largura] = '\0';
}

/* Interpreta 1 registro do formato antigo. */
static int ler_legado(FILE *f, Produto *p)
{
    char b[TAM_REGISTRO_LEGADO], tmp[16];
    if (fread(b, 1, sizeof b, f) != sizeof b || b[L_FIM] != '\n') return -1;
    memcpy(tmp, b + L_ID, 10); tmp[10] = '\0';
    p->id = strtoll(tmp, NULL, 10);
    texto(p->marca, b + L_MARCA, TAM_MARCA);
    texto(p->categoria, b + L_CATEGORIA, TAM_CATEGORIA);
    memcpy(tmp, b + L_PRECO, 11); tmp[11] = '\0';
    p->preco = strtod(tmp, NULL);
    p->status = b[L_STATUS];
    return 0;
}

static int iguais(const Produto *x, const Produto *y)
{
    return x->id == y->id && x->preco == y->preco && x->status == y->status &&
           strcmp(x->marca, y->marca) == 0 && strcmp(x->categoria, y->categoria) == 0;
}

static long tamanho(const char *caminho)
{
    FILE *f = fopen(caminho, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long t = ftell(f);
    fclose(f);
    return t;
}

/* Converte origem -> destino; retorna o numero de registros ou -1. */
static long converter(const char *origem, const char *destino)
{
    FILE *in = fopen(origem, "rb"), *out = fopen(destino, "wb");
    long n = tamanho(origem) / TAM_REGISTRO_LEGADO;
    int erro = !in || !out;
    for (long i = 0; !erro && i < n; i++) {
        Produto p;
        erro = ler_legado(in, &p) || produto_gravar_seq(out, &p);
        if (erro) fprintf(stderr, "Erro no registro %ld de %s.\n", i, origem);
    }
    if (in) fclose(in);
    if (out && fclose(out) != 0) erro = 1;
    return erro ? -1 : n;
}

static long divergencias(const char *antigo, const char *novo, long n)
{
    FILE *a = fopen(antigo, "rb"), *b = fopen(novo, "rb");
    long d = 0;
    for (long i = 0; i < n; i++) {
        Produto x, y;
        if (!a || !b || ler_legado(a, &x) || produto_ler_seq(b, &y) || !iguais(&x, &y)) d++;
    }
    if (a) fclose(a);
    if (b) fclose(b);
    return d;
}

int main(int argc, char *argv[])
{
    if (argc != 2) { fprintf(stderr, "Uso: %s <diretorio_dos_dados>\n", argv[0]); return 1; }
    const char *dir = argv[1];
    char bin[512], novo[512], bak[512], idx[512], ovf[512], ovf_novo[512], ovf_bak[512];
    snprintf(bin, sizeof bin, "%s/produtos.bin", dir);
    snprintf(novo, sizeof novo, "%s/produtos.novo", dir);
    snprintf(bak, sizeof bak, "%s/produtos_93bytes.bak", dir);
    snprintf(idx, sizeof idx, "%s/produtos.idx", dir);
    snprintf(ovf, sizeof ovf, "%s/produtos.ovf", dir);
    snprintf(ovf_novo, sizeof ovf_novo, "%s/produtos_ovf.novo", dir);
    snprintf(ovf_bak, sizeof ovf_bak, "%s/produtos_ovf_93bytes.bak", dir);

    long tam = tamanho(bin), tam_ovf = tamanho(ovf);
    if (tam < 0) { perror(bin); return 1; }
    if (tam <= 0 || tam % TAM_REGISTRO_LEGADO != 0 || (tam_ovf > 0 && tam_ovf % TAM_REGISTRO_LEGADO != 0)) {
        fprintf(stderr, "%s nao esta no formato antigo de %d bytes por registro%s.\n", bin, TAM_REGISTRO_LEGADO,
                tam % TAM_REGISTRO == 0 ? " (parece ja estar no formato novo)" : "");
        return 1;
    }

    if (produto_dicionario_novo(dir) != 0) { fprintf(stderr, "Diretorio invalido.\n"); return 1; }
    long n = converter(bin, novo), n_ovf = tam_ovf > 0 ? converter(ovf, ovf_novo) : 0;
    if (n < 0 || n_ovf < 0 || produto_dicionario_salvar() != 0) {
        fprintf(stderr, "Erro na conversao; nada foi alterado.\n");
        remove(novo); remove(ovf_novo);
        return 1;
    }
    long div = divergencias(bin, novo, n) + (n_ovf > 0 ? divergencias(ovf, ovf_novo, n_ovf) : 0);
    if (div) {
        fprintf(stderr, "Conferencia falhou (%ld divergencias); os arquivos originais foram mantidos.\n", div);
        remove(novo); remove(ovf_novo);
        return 1;
    }

    remove(bak);
    if (rename(bin, bak) != 0 || rename(novo, bin) != 0) { perror("rename"); return 1; }
    if (n_ovf > 0) {
        remove(ovf_bak);
        if (rename(ovf, ovf_bak) != 0 || rename(ovf_novo, ovf) != 0) { perror("rename overflow"); return 1; }
    }
    remove(idx);                                  /* o indice e reconstruido sobre o arquivo novo */
    if (indice_construir(bin, idx) != 0) { fprintf(stderr, "Falha ao reconstruir o indice.\n"); return 1; }

    long antes = n * TAM_REGISTRO_LEGADO, depois = n * TAM_REGISTRO;
    printf("Convertidos %ld registros%s, conferidos campo a campo: 0 divergencias.\n", n,
           n_ovf > 0 ? " (e o overflow)" : "");
    printf("Tamanho do registro: %d -> %d bytes\n", TAM_REGISTRO_LEGADO, TAM_REGISTRO);
    printf("Tamanho do arquivo : %ld -> %ld bytes (economia de %ld bytes, %.2f%%)\n",
           antes, depois, antes - depois, 100.0 * (double)(antes - depois) / (double)antes);
    const Dicionario *d = produto_dicionario();
    printf("Dicionario de categorias: %d entradas em %s/produtos.dic\n", d->n, dir);
    printf("Original preservado em %s; indice reconstruido.\n", bak);
    return 0;
}
