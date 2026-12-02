# Modulo de acessos. Este arquivo e incluido automaticamente pelo Makefile principal.
ALVOS += acessos gerar_acessos
TESTES += teste_acessos teste_hash_acessos

HASH_ACESSOS = src/hash_acessos.c src/experimentos_hash.c
acessos: src/menu_acessos.c src/acessos.c $(HASH_ACESSOS) src/acessos.h src/hash_acessos.h src/experimentos_hash.h
	$(CC) $(CFLAGS) -o $@ src/menu_acessos.c src/acessos.c $(HASH_ACESSOS)

gerar_acessos: src/gerar_acessos.c src/acessos.c src/acessos.h
	$(CC) $(CFLAGS) -o $@ src/gerar_acessos.c src/acessos.c

teste_acessos: tests/teste_acessos.c src/acessos.c src/acessos.h
	$(CC) $(CFLAGS) -DACESSOS_K=3 -DACESSOS_M=2 -Isrc -o $@ tests/teste_acessos.c src/acessos.c

# Testes especificos da Parte II.
teste_hash_acessos: tests/teste_hash_acessos.c src/acessos.c src/hash_acessos.c src/acessos.h src/hash_acessos.h
	$(CC) $(CFLAGS) -Isrc -o $@ tests/teste_hash_acessos.c src/acessos.c src/hash_acessos.c
