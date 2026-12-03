
# Trabalho 1 - Arquivos de produtos e acessos (sequencial-indexado)

## Compilar e executar

```bash
make                                            # gera os programas de produtos e acessos
make teste                                      # testes automatizados

./gerar_produtos data 100000 2019-Nov.csv       # gera produtos.bin, produtos.idx e produtos.dic
./gerar_acessos data 100000 2019-Nov.csv        # gera acessos.bin e acessos.idx

./produtos data                                 # menu de produtos (inclui a árvore B+ em memória)
./acessos data                                  # menu de acessos

./converter_produtos data                       # só se o produtos.bin ainda estiver no formato antigo (93 bytes)
```

O valor `0` nos geradores indica que não há limite de linhas. Os arquivos CSV foram obtidos do dataset disponibilizado no Kaggle.

Dataset: https://www.kaggle.com/datasets/mkechinov/ecommerce-behavior-data-from-multi-category-store

## produtos.bin (registro fixo de 54 bytes, terminado em '\n')

| Campo | Bytes | Observacao |
|-------|-------|------------|
| id_produto | 10 | chave unica, zeros a esquerda |
| marca | 30 | preenchido com espacos |
| categoria | 1 | **código** da categoria (compressão por dicionário, ver `produtos.dic`; 0 = sem categoria) |
| preco | 11 | `%011.2f` (ex.: 00001299.90) |
| status | 1 | `A` ativo / `R` removido (remocao logica) |
| fim | 1 | `\n` |

Posicao do registro n = n * 54. Ordenado por id_produto. (Antes da compressão o registro tinha 93 bytes, com a categoria em texto de 40 bytes.)

## produtos.idx (indice parcial de 2 niveis)

Cabecalho (48 bytes: magic, K, M, n_registros, n_nivel1, n_nivel2), depois o nivel 2 e o nivel 1, com entradas de 16 bytes `(chave int64, posicao int64)`.

- Nivel 1: 1 entrada a cada K = 100 registros do arquivo de dados.
- Nivel 2: 1 entrada a cada M = 100 entradas do nivel 1.
- Consulta: busca binaria no nivel 2 -> busca binaria no bloco do nivel 1 -> seek no arquivo de dados e varredura de ate K registros. Tudo com fseek/fread no arquivo.
- Ao abrir, o indice e validado (magic, n_registros, tamanho); se invalido, e reconstruido.

## acessos.bin (registro fixo de 113 bytes, terminado em '\n')

| Campo | Bytes | Observacao |
|-------|-------|------------|
| id_evento | 12 | chave unica sequencial, zeros a esquerda |
| data_hora | 19 | data e hora do evento |
| tipo | 16 | tipo de evento, preenchido com espacos |
| id_produto | 12 | identificador do produto |
| id_usuario | 12 | identificador do usuario |
| sessao | 40 | identificador da sessao, preenchido com espacos |
| status | 1 | `A` ativo |
| fim | 1 | `\n` |

Posicao do registro n = n * 113. Ordenado por id_evento.

Os identificadores dos eventos sao gerados sequencialmente a partir dos registros validos do dataset, permitindo que cada acesso possua uma chave unica.

## acessos.idx (indice parcial de 2 niveis)

Cabecalho (48 bytes: magic, K, M, n_registros, n_nivel1, n_nivel2), seguido pelo nivel 2 e pelo nivel 1, com entradas de 16 bytes `(chave int64, posicao int64)`.

- Nivel 1: 1 entrada a cada K = 100 registros do arquivo de dados.
- Nivel 2: 1 entrada a cada M = 100 entradas do nivel 1.
- Consulta: busca binaria no nivel 2 -> busca binaria no bloco do nivel 1 -> seek no arquivo de dados e varredura de ate K registros.
- Ao abrir, o indice e validado. Se estiver ausente ou invalido, e reconstruido.

## Insercao, remocao e reconstrucao

### Produtos

- Remocao: logica (status = `R`), no principal ou no overflow.
- Insercao: anexada a `produtos.ovf` (nao ordenado, ate 100 registros).
- Reorganizacao: com overflow cheio, por comando, ou ao sair com overflow nao vazio -> merge em streaming (principal sem removidos + overflow ordenado) em arquivo temporario, troca do arquivo e reconstrucao/gravacao do indice.

### Acessos

- Insercao: realizada em ordem crescente de id_evento, por meio da reescrita sequencial do arquivo de dados.
- Remocao: fisica, com reescrita do arquivo sem o registro removido.
- Reconstrucao: o indice parcial e reconstruido apos cada insercao ou remocao.
- As operacoes utilizam leitura e escrita sequencial, sem carregar todos os registros na memoria RAM.

## Perguntas de pesquisa

Para o desenvolvimento do trabalho, foram definidas tres perguntas a serem respondidas utilizando os arquivos de dados do e-commerce:

**1. Qual e a marca, categoria e preco de um produto a partir de seu identificador?**

A consulta utiliza o arquivo `produtos.bin` para localizar o produto e apresentar suas informacoes. Pode ser executada pelo programa `produtos`, utilizando a pesquisa binaria ou o indice parcial.

**2. Quais sao os dados de um evento especifico realizado no e-commerce?**

A consulta utiliza o arquivo `acessos.bin` para localizar um evento pelo seu identificador e apresentar sua data, tipo, produto, usuario e sessao. O programa permite realizar essa pesquisa diretamente no arquivo ou utilizando o indice parcial.

**3. Como verificar se um produto está cadastrado e ativo utilizando seu identificador e o índice parcial?**

A consulta utiliza o índice parcial de produtos para localizar a região do arquivo onde o registro deve estar armazenado. Em seguida, realiza a pesquisa no bloco correspondente e verifica a existência e a situação do produto, sem precisar percorrer todo o arquivo de dados.

## Validacao com dados reais

Para validar a implementacao, foi utilizada uma amostra de 100.000 eventos do dataset *eCommerce behavior data from multi category store*, disponibilizado no Kaggle.

A partir dessa amostra, foram gerados:

- 20.675 registros distintos de produtos;
- 100.000 registros de acessos;
- Um indice parcial para produtos;
- Um indice parcial para acessos.

Os arquivos de dados e indices gerados estao disponiveis no diretorio `data/`.

Para executar os testes automatizados dos dois modulos:

```bash
make teste
```

As operacoes de consulta, insercao e remocao podem ser verificadas diretamente pelos menus dos programas `produtos` e `acessos`.

---

# Trabalho 2 - Índices em memória - árvore B+ e tabela hash


```bash
make acessos
./acessos data
make teste
```

As opcoes 1 a 8 permanecem disponiveis. As opcoes 9 a 12 permitem criar a hash,
consultar por id_usuario (ate 10 registros exibidos), consultar qualquer balde
(de 0 a 32748) e testar a recriacao apos remocao/inclusao em uma copia
temporaria. A hash so existe em memoria.
Digite M para mostrar novamente o menu.

## Índice em memória utilizando tabela hash

O índice foi construído sobre a coluna id_usuario do arquivo de acessos, utilizando uma tabela hash de 32.749 posições (baldes) e uma função hash baseada no método da divisão (id_usuario % 32749).

Como estratégia de resolução de colisões, foi utilizado o encadeamento separado por meio de listas simplesmente encadeadas. Quando usuários distintos são direcionados ao mesmo balde, eles são armazenados em uma lista encadeada associada àquele balde. Cada usuário possui uma lista de posições dos seus respectivos registros no arquivo de dados.

Dessa forma, é possível armazenar usuários distintos em um mesmo balde sem perder informações, bem como recuperar todos os acessos de determinado usuário sem realizar uma busca exaustiva no arquivo.

Em operações de inclusão e remoção de registros, o índice hash é recriado integralmente, garantindo a consistência das posições armazenadas, uma vez que essas operações podem deslocar os registros no arquivo de dados.

## Índice em memória utilizando árvore B+

O índice foi construído sobre `id_produto`, a chave de ordenação de `produtos.bin`, e está integrado ao menu do programa `produtos` (opções 10 a 13), assim como a hash está no menu de acessos. Digite `M` para mostrar o menu.

```bash
make produtos
./produtos data
make teste
```

| Opção | Função |
|---|---|
| 10 | Criar/recriar a árvore B+ (por inserção chave a chave ou por carga ordenada), mostrando o tempo de criação |
| 11 | Consultar um produto pelo índice parcial (arquivo) e pela B+ (memória), com tempos e leituras |
| 12 | Mostrar o caminho da busca e a folha da B+ que contém um id |
| 13 | Testar remoção, inclusão e inclusão com reorganização em uma cópia temporária, validando a B+ |

**Ordem da árvore a partir do tamanho da página.** Cada nó ocupa uma página de 4096 bytes. Nó interno: 8 B de cabeçalho + `n` chaves de 8 B + `n+1` ponteiros de 8 B, logo `8 + 8n + 8(n+1) <= 4096` e **n = 255 chaves por nó (256 filhos)**. Folha: 8 B de cabeçalho + 8 B do ponteiro para a próxima folha + `n` entradas de 16 B (chave + endereço), logo **n = 255 entradas por folha**. O nó ocupa exatamente 4096 bytes (`_Static_assert`). A página pode ser alterada com `-DPAGINA_BYTES=...`.

**Estrutura.** Árvore B+: os endereços dos registros ficam só nas folhas, os nós internos guardam chaves separadoras e as folhas são encadeadas. O endereço é o número do registro em `produtos.bin` (valor >= 0) ou do registro em `produtos.ovf` (valor < 0, `-pos-1`), para que a árvore também aponte para a área de overflow da Parte 1.

**Atualização acompanhando a Parte 1.**

- Inclusão (opção 5): o produto vai para o overflow e a chave entra na árvore (divisão de nós quando a folha enche).
- Remoção (opção 6): a remoção no arquivo é lógica (`status = R`) e a chave sai da árvore por **remoção preguiçosa** (sem fundir nós; a árvore continua correta).
- Reorganização (overflow cheio ou opção 7): todas as posições do arquivo mudam, então a árvore é **reconstruída**.
- Se a árvore ainda não foi criada, as opções 5, 6 e 7 funcionam como na Parte 1.

A construção por inserção deixa as folhas com cerca de 50% de ocupação; a carga ordenada (opção 10, modo 2) as deixa com cerca de 99%.

## Compressão por codificação de dicionário (categoria de produtos)

O campo `categoria` (40 bytes de texto, com poucas categorias distintas) passou a ser um **código de 1 byte**: `0` = sem categoria (muitos produtos não têm) e `1..255` = entrada do dicionário `produtos.dic`, que é um arquivo de texto e cresce quando aparece uma categoria nova (até 255 categorias distintas; acima disso o programa recusa gravar em vez de perder informação). O registro continua de tamanho fixo, só diminuiu: **93 → 54 bytes (−41,94%)**; com 20.675 produtos, 1.922.775 → 1.116.450 bytes, com 121 categorias no dicionário.

A compressão é sem perdas e transparente: ao ler, o código volta a ser o texto, e menus e consultas continuam mostrando a categoria. `posição = n * 54` continua valendo para `fseek` e para o índice parcial.

Um `produtos.bin` no formato antigo é recusado com uma mensagem; para passar ao novo use `./converter_produtos data` (confere campo a campo, guarda o original em `produtos_93bytes.bak` e reconstrói `produtos.idx`).

## Testes da árvore B+ e da compressão

`make teste` inclui, além dos testes anteriores: B+ contra um modelo simples (página de 4 KB e de 64 B, para forçar muitas divisões), compressão da categoria (dicionário, categoria vazia, persistência, dicionário cheio, formato antigo) e integração da B+ com `produtos.bin` e o overflow, incluindo o experimento da opção 13.
