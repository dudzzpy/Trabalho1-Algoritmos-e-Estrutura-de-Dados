CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=c11
COMUM   = src/produto.c src/indice.c src/tabela.c src/compressao.c
# Parte 2 (produtos): arvore B+ em memoria, integracao com os arquivos e experimentos.
BMAIS   = src/arvore_bmais.c src/bmais_produtos.c src/experimentos_bmais.c src/tempo.c
HEADERS = $(wildcard src/*.h)

# Alvos de cada parte do projeto. A parte dos acessos (colega) NAO edita este
# arquivo: cria um acessos.mk que acrescenta seus alvos a ALVOS e TESTES.
ALVOS   = produtos gerar_produtos converter_produtos
TESTES  = teste_produtos teste_compressao teste_bmais teste_bmais_pagina_pequena teste_bmais_produtos

-include acessos.mk

.DEFAULT_GOAL := all
.PHONY: all teste clean

all: data $(ALVOS)

# O git nao versiona pastas vazias; garante que data/ exista.
data:
	mkdir -p data

produtos: src/main.c $(COMUM) $(BMAIS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ src/main.c $(COMUM) $(BMAIS)

gerar_produtos: src/gerar_produtos.c src/produto.c src/indice.c src/compressao.c $(HEADERS)
	$(CC) $(CFLAGS) -o $@ src/gerar_produtos.c src/produto.c src/indice.c src/compressao.c

# Converte produtos.bin do formato antigo (93 bytes) para o comprimido (54 bytes).
converter_produtos: src/converter_produtos.c src/produto.c src/indice.c src/compressao.c $(HEADERS)
	$(CC) $(CFLAGS) -o $@ src/converter_produtos.c src/produto.c src/indice.c src/compressao.c

# Intervalos pequenos exercitam os 2 niveis do indice e a reorganizacao.
teste_produtos: tests/teste_produtos.c $(COMUM) $(HEADERS)
	$(CC) $(CFLAGS) -DINTERVALO_NIVEL1=7 -DINTERVALO_NIVEL2=5 -DLIMITE_OVERFLOW=20 \
	    -Isrc -o $@ tests/teste_produtos.c $(COMUM)

teste_compressao: tests/teste_compressao.c $(COMUM) $(HEADERS)
	$(CC) $(CFLAGS) -Isrc -o $@ tests/teste_compressao.c $(COMUM)

teste_bmais: tests/teste_bmais.c src/arvore_bmais.c src/arvore_bmais.h
	$(CC) $(CFLAGS) -Isrc -o $@ tests/teste_bmais.c src/arvore_bmais.c

# pagina minuscula (ordem 3): muitas divisoes e arvore profunda
teste_bmais_pagina_pequena: tests/teste_bmais.c src/arvore_bmais.c src/arvore_bmais.h
	$(CC) $(CFLAGS) -DPAGINA_BYTES=64 -Isrc -o $@ tests/teste_bmais.c src/arvore_bmais.c

teste_bmais_produtos: tests/teste_bmais_produtos.c $(COMUM) $(BMAIS) $(HEADERS)
	$(CC) $(CFLAGS) -DINTERVALO_NIVEL1=7 -DINTERVALO_NIVEL2=5 -DLIMITE_OVERFLOW=20 \
	    -Isrc -o $@ tests/teste_bmais_produtos.c $(COMUM) $(BMAIS)

teste: $(TESTES)
	@for t in $(TESTES); do echo "== $$t"; ./$$t || exit 1; done

clean:
	rm -f $(ALVOS) $(TESTES)
	rm -rf teste_dados_* experimento_bmais_tmp
