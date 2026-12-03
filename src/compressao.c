#include "compressao.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char CABECALHO_DIC[] = "PRDIC01";

void dic_iniciar(Dicionario *d)
{
    memset(d, 0, sizeof *d);
}

int dic_codigo(Dicionario *d, const char *texto, int inserir)
{
    if (!texto[0]) return 0;
    for (int i = 0; i < d->n; i++)
        if (strcmp(d->texto[i], texto) == 0) return i + 1;
    if (!inserir || d->n >= DIC_MAX_ENTRADAS || strlen(texto) > DIC_TAM_TEXTO) return -1;
    snprintf(d->texto[d->n], sizeof d->texto[0], "%s", texto);
    d->n++;
    d->alterado = 1;
    return d->n;
}

const char *dic_texto(const Dicionario *d, int codigo)
{
    if (codigo == 0) return "";
    return codigo >= 1 && codigo <= d->n ? d->texto[codigo - 1] : NULL;
}

int dic_salvar(Dicionario *d, const char *caminho)
{
    FILE *f = fopen(caminho, "w");
    if (!f) return -1;
    int erro = fprintf(f, "%s\n", CABECALHO_DIC) < 0;
    for (int i = 0; !erro && i < d->n; i++)
        erro = fprintf(f, "%d %s\n", i + 1, d->texto[i]) < 0;
    if (fclose(f) != 0) erro = 1;
    if (!erro) d->alterado = 0;
    return erro ? -1 : 0;
}

int dic_carregar(Dicionario *d, const char *caminho)
{
    FILE *f = fopen(caminho, "r");
    if (!f) return 1;
    Dicionario novo;
    dic_iniciar(&novo);
    char linha[128];
    int ok = fgets(linha, sizeof linha, f) != NULL;
    if (ok) {
        linha[strcspn(linha, "\r\n")] = '\0';
        ok = strcmp(linha, CABECALHO_DIC) == 0;
    }
    while (ok && fgets(linha, sizeof linha, f)) {
        linha[strcspn(linha, "\r\n")] = '\0';
        if (!linha[0]) continue;
        char *fim;
        long codigo = strtol(linha, &fim, 10);
        if (fim == linha || *fim != ' ' || codigo != novo.n + 1 || novo.n >= DIC_MAX_ENTRADAS ||
            fim[1] == '\0' || strlen(fim + 1) > DIC_TAM_TEXTO) { ok = 0; break; }
        snprintf(novo.texto[novo.n], sizeof novo.texto[0], "%s", fim + 1);
        novo.n++;
    }
    int fim_ruim = ferror(f);
    fclose(f);
    if (!ok || fim_ruim) return -1;
    *d = novo;                      /* dicionario vazio (so o cabecalho) tambem e valido */
    return 0;
}
