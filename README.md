# Atividade IBGE: grafos e localização de municípios

Atividade de Laboratório de Algoritmos e Estruturas de Dados II (UFERSA). Cada município é um vértice, uma rota entre duas cidades é uma aresta, e a distância entre elas (calculada com a fórmula de Haversine, R = 6371 km) é o peso da aresta. Os dados dos municípios vêm da biblioteca IBGE fornecida pelo professor, escrita em C.

## Integrantes

- Pedro Gabriel Alves Fernandes
- Kaualy Costa Nascimento
- Francisco Eduardo de Andrade Oliveira

## Estrutura do repositório

```
.
├── include/     # cabeçalho da biblioteca (ibge_api.h)
├── lib/         # biblioteca compilada (libibge.so)
├── questoes/    # código de cada questão (q1.c, q2.c, ...)
├── docs/        # enunciado (atividade.md) e fluxogramas
└── README.md
```

## Como compilar e executar

A biblioteca usa o `curl` para consultar a API do IBGE, então ele precisa estar instalado e é preciso ter acesso à internet. Para compilar uma questão (exemplo com a Questão 5):

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Iinclude \
    questoes/q5.c -Llib -libge -lm \
    -Wl,-rpath,'$ORIGIN/../lib' -o questoes/q5

./questoes/q5
```

O `-lm` é necessário por causa das funções de `math.h` (`sin`, `cos`, `atan2`, `sqrt`).

## Questões

| Questão | O que resolve | Técnica |
| --- | --- | --- |
| 1 | Distância entre Pau dos Ferros e Mossoró | Haversine |
| 2 | 10 cidades mais próximas de Pau dos Ferros (RN, PB e CE) | Ordenação com `qsort` |
| 3 | Cidades do RN a até 100 km de Mossoró e de Pau dos Ferros ao mesmo tempo | Filtro por raio |
| 5 | Existe rota entre Pau dos Ferros e Natal com arestas de até 20 km? | Grafo + BFS |
| 6 | Menor rota entre Pau dos Ferros e João Pessoa (RN, CE e PB, até 30 km) | Dijkstra |
| 7 | Município com mais vizinhos (até 15 km) por estado | Grau dos vértices |
| 8 | Caixeiro viajante com 19 municípios do RN, partindo de Acari | Held-Karp (exato) |

A atividade não tem a questão 4, por isso a numeração pula do 3 para o 5.

## Alguns resultados

- **Questão 3:** 8 municípios do RN estão a até 100 km das duas cidades.
- **Questão 5:** com arestas de até 20 km, não existe rota entre Pau dos Ferros e Natal.
- **Questão 7:** o grafo tem 5570 vértices e 2965 arestas; o maior grau (9 vizinhos) ficou no Rio Grande do Sul.
- **Questão 8:** a rota ótima tem 993,81 km em linha reta. No Google Maps, a mesma ordem de visitação somou 1.398 km.

Os demais resultados e a discussão completa estão no relatório.

## Observações

- Todas as distâncias são em linha reta (grande círculo) entre os centros das caixas envolventes dos municípios, e não distâncias por rodovia.
- O arquivo `municipios_cache.csv`, gerado localmente, está no `.gitignore` e não é versionado.
