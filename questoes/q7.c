/*
 * Questão 7 - Município com mais vizinhos por estado
 *
 * Vértices: todos os municípios do Brasil.
 * Arestas:  duas cidades são ligadas quando a distância de Haversine entre
 *           elas é <= LIMITE_KM (15 km), mesmo que sejam de UFs diferentes.
 * Objetivo: para cada UF (e o DF), achar o município de maior grau (mais
 *           vizinhos), mostrando todos em caso de empate e quantos vizinhos
 *           são de outra UF.
 *
 * Compilação (a partir da raiz do projeto):
 *   gcc -std=c11 -Wall -Wextra -Wpedantic -Iinclude src/questao7.c \
 *     -Llib -libge -lm -Wl,-rpath,'$ORIGIN/../lib' -o build/questao7
 *
 * ATENÇÃO: são ~5.570 consultas à API. A primeira execução demora bastante,
 * mas cada município consultado é salvo no cache na hora. Se você interromper
 * (Ctrl+C) ou der erro, é só rodar de novo: ele continua de onde parou.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ibge_api.h"

#define RAIO_TERRA_KM 6371.0
#ifndef LIMITE_KM
#define LIMITE_KM 15.0 /* pode ser trocado na compilação: -DLIMITE_KM=20 */
#endif
#define ARQUIVO_CACHE "municipios_brasil_cache.csv"
#define TENTATIVAS 3
#define MAX_UF 27 /* 26 estados + Distrito Federal */

/* M_PI não existe em C11 estrito, por isso definimos o valor aqui. */
static const double PI = 3.14159265358979323846;

/* ---------- Estruturas ---------- */

/* Uma aresta que sai de um vértice: para onde vai e quanto pesa (km). */
typedef struct {
    int destino;
    double peso;
} Aresta;

/* Lista de adjacência de um vértice (vetor dinâmico de arestas).
 * O grau do vértice é simplesmente o tamanho da lista (qtd). */
typedef struct {
    Aresta *itens;
    int qtd;
    int cap;
} ListaAdj;

/* Vetor dinâmico de inteiros, usado para guardar os códigos IBGE. */
typedef struct {
    int *itens;
    int qtd;
    int cap;
} VetorInt;

/* Maior grau encontrado em cada UF. */
typedef struct {
    char sigla[IBGE_SIGLA_UF_TAMANHO];
    int maxGrau;
} ResumoUF;

/* ---------- Geografia ---------- */

static double paraRadianos(double graus) {
    return graus * PI / 180.0;
}

/* Distância de grande círculo (Haversine), em km. */
static double haversine(double lat1, double lon1, double lat2, double lon2) {
    double phi1 = paraRadianos(lat1);
    double phi2 = paraRadianos(lat2);
    double dPhi = phi2 - phi1;
    double dLambda = paraRadianos(lon2) - paraRadianos(lon1);

    double a = sin(dPhi / 2) * sin(dPhi / 2) +
               cos(phi1) * cos(phi2) * sin(dLambda / 2) * sin(dLambda / 2);
    double c = 2 * atan2(sqrt(a), sqrt(1 - a));
    return RAIO_TERRA_KM * c;
}

static double distanciaEntre(const Municipio *a, const Municipio *b) {
    return haversine(a->latitude, a->longitude, b->latitude, b->longitude);
}

/* ---------- Leitura dos dados (API do IBGE + cache incremental) ---------- */

/* Callback da ibgeListarMunicipios: guarda o código de TODOS os municípios. */
static int coletarCodigo(int codigo, const char *nome, void *contexto) {
    VetorInt *v = contexto;
    (void)nome;

    if (v->qtd == v->cap) {
        int novaCap = v->cap ? v->cap * 2 : 1024;
        int *novo = realloc(v->itens, (size_t)novaCap * sizeof(int));
        if (novo == NULL) {
            return 0; /* sem memória: interrompe a listagem */
        }
        v->itens = novo;
        v->cap = novaCap;
    }
    v->itens[v->qtd++] = codigo;
    return 1;
}

/* Acrescenta um município ao vetor dinâmico. Devolve 0 se faltar memória. */
static int anexarMunicipio(Municipio **v, int *qtd, int *cap, const Municipio *m) {
    if (*qtd == *cap) {
        int novaCap = *cap ? *cap * 2 : 1024;
        Municipio *novo = realloc(*v, (size_t)novaCap * sizeof(Municipio));
        if (novo == NULL) {
            return 0;
        }
        *v = novo;
        *cap = novaCap;
    }
    (*v)[(*qtd)++] = *m;
    return 1;
}

/* Lê o cache (se existir) e acrescenta os municípios ao vetor. */
static void carregarCache(Municipio **v, int *qtd, int *cap) {
    FILE *f = fopen(ARQUIVO_CACHE, "r");
    if (f == NULL) {
        return;
    }
    Municipio m;
    memset(&m, 0, sizeof m);
    while (fscanf(f, "%d;%127[^;];%2[^;];%lf;%lf\n", &m.codigo, m.nome, m.uf, &m.latitude,
                  &m.longitude) == 5) {
        if (!anexarMunicipio(v, qtd, cap, &m)) {
            break;
        }
    }
    fclose(f);
}

static int jaTemNoVetor(const Municipio *v, int qtd, int codigo) {
    for (int i = 0; i < qtd; i++) {
        if (v[i].codigo == codigo) {
            return 1;
        }
    }
    return 0;
}

/* Carrega o cache e consulta na API só os municípios que ainda faltam,
 * salvando cada um no arquivo assim que chega. */
static int carregarDados(Municipio **lista, int *n) {
    Municipio *v = NULL;
    int qtd = 0, cap = 0;

    carregarCache(&v, &qtd, &cap);
    printf("Cache: %d municípios já salvos em %s.\n", qtd, ARQUIVO_CACHE);

    VetorInt codigos = {NULL, 0, 0};
    IbgeStatus st = ibgeListarMunicipios(coletarCodigo, &codigos);
    if (st != IBGE_OK || codigos.qtd == 0) {
        fprintf(stderr, "Aviso: não foi possível listar os municípios (%s).\n",
                ibgeStatusMensagem(st));
        if (qtd == 0) {
            free(codigos.itens);
            free(v);
            return 0;
        }
        fprintf(stderr, "Usando somente os dados do cache.\n");
    } else {
        int pendentes = 0;
        for (int i = 0; i < codigos.qtd; i++) {
            if (!jaTemNoVetor(v, qtd, codigos.itens[i])) {
                pendentes++;
            }
        }

        if (pendentes > 0) {
            printf("Faltam %d municípios. Consultando a API (demora)...\n", pendentes);
            FILE *f = fopen(ARQUIVO_CACHE, "a");
            int novos = 0, falhas = 0;
            Municipio m;

            for (int i = 0; i < codigos.qtd; i++) {
                if (jaTemNoVetor(v, qtd, codigos.itens[i])) {
                    continue;
                }
                IbgeStatus s = IBGE_ERRO_CONEXAO;
                for (int t = 0; t < TENTATIVAS && s != IBGE_OK; t++) {
                    s = ibgeBuscarMunicipio(codigos.itens[i], &m);
                }
                if (s != IBGE_OK) {
                    falhas++;
                    continue;
                }
                if (!anexarMunicipio(&v, &qtd, &cap, &m)) {
                    break;
                }
                if (f != NULL) {
                    fprintf(f, "%d;%s;%s;%.6f;%.6f\n", m.codigo, m.nome, m.uf, m.latitude,
                            m.longitude);
                    fflush(f); /* grava já: se interromper, nada se perde */
                }
                novos++;
                if (novos % 50 == 0) {
                    fprintf(stderr, "Consultados %d/%d...\n", novos, pendentes);
                }
            }
            if (f != NULL) {
                fclose(f);
            }
            if (falhas > 0) {
                fprintf(stderr,
                        "Aviso: %d municípios falharam. Rode de novo para tentar outra vez;\n"
                        "o resultado só é confiável com todos os municípios.\n",
                        falhas);
            }
        }
    }

    free(codigos.itens);
    *lista = v;
    *n = qtd;
    return qtd > 0;
}

/* ---------- Grafo ---------- */

static int adicionarAresta(ListaAdj *l, int destino, double peso) {
    if (l->qtd == l->cap) {
        int novaCap = l->cap ? l->cap * 2 : 4;
        Aresta *novo = realloc(l->itens, (size_t)novaCap * sizeof(Aresta));
        if (novo == NULL) {
            return 0;
        }
        l->itens = novo;
        l->cap = novaCap;
    }
    l->itens[l->qtd].destino = destino;
    l->itens[l->qtd].peso = peso;
    l->qtd++;
    return 1;
}

/* Grafo não direcionado: cada ligação vira duas arestas (i->j e j->i).
 * Não olhamos a UF: cidades de fronteira podem ter vizinhas de outro estado.
 * Devolve o número de ligações (pares) criadas, ou -1 em caso de erro. */
static long construirGrafo(const Municipio *m, int n, ListaAdj *g) {
    long ligacoes = 0;
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            double d = distanciaEntre(&m[i], &m[j]);
            if (d <= LIMITE_KM) {
                if (!adicionarAresta(&g[i], j, d) || !adicionarAresta(&g[j], i, d)) {
                    return -1;
                }
                ligacoes++;
            }
        }
    }
    return ligacoes;
}

/* ---------- Resultado por UF ---------- */

static int compararUF(const void *a, const void *b) {
    return strcmp(((const ResumoUF *)a)->sigla, ((const ResumoUF *)b)->sigla);
}

/* Descobre as UFs presentes e o maior grau de cada uma. */
static int calcularMaiorGrauPorUF(const Municipio *m, int n, const ListaAdj *g, ResumoUF *uf) {
    int nUF = 0;
    for (int i = 0; i < n; i++) {
        int j = 0;
        while (j < nUF && strcmp(uf[j].sigla, m[i].uf) != 0) {
            j++;
        }
        if (j == nUF) {
            if (nUF == MAX_UF) {
                fprintf(stderr, "Aviso: UF inesperada '%s' ignorada.\n", m[i].uf);
                continue;
            }
            strcpy(uf[nUF].sigla, m[i].uf);
            uf[nUF].maxGrau = g[i].qtd;
            nUF++;
        } else if (g[i].qtd > uf[j].maxGrau) {
            uf[j].maxGrau = g[i].qtd;
        }
    }
    qsort(uf, (size_t)nUF, sizeof(ResumoUF), compararUF);
    return nUF;
}

/* Quantos vizinhos do município i pertencem a outra UF. */
static int vizinhosDeOutraUF(const Municipio *m, const ListaAdj *g, int i) {
    int outros = 0;
    for (int k = 0; k < g[i].qtd; k++) {
        if (strcmp(m[g[i].itens[k].destino].uf, m[i].uf) != 0) {
            outros++;
        }
    }
    return outros;
}

int main(void) {
    Municipio *m = NULL;
    int n = 0;

    if (!carregarDados(&m, &n)) {
        return 1;
    }

    ListaAdj *g = calloc((size_t)n, sizeof(ListaAdj));
    if (g == NULL) {
        fprintf(stderr, "Sem memória.\n");
        free(m);
        return 1;
    }

    long ligacoes = construirGrafo(m, n, g);
    if (ligacoes < 0) {
        fprintf(stderr, "Erro ao construir o grafo.\n");
        return 1;
    }
    printf("Grafo: %d vértices, %ld arestas (limite de %.0f km).\n\n", n, ligacoes,
           (double)LIMITE_KM);

    ResumoUF uf[MAX_UF];
    int nUF = calcularMaiorGrauPorUF(m, n, g, uf);

    printf("Município(s) com mais vizinhos em cada UF:\n");
    for (int u = 0; u < nUF; u++) {
        if (uf[u].maxGrau == 0) {
            printf("%s | nenhum município tem vizinhos a até %.0f km\n", uf[u].sigla,
                   (double)LIMITE_KM);
            continue;
        }
        for (int i = 0; i < n; i++) {
            if (strcmp(m[i].uf, uf[u].sigla) == 0 && g[i].qtd == uf[u].maxGrau) {
                printf("%s | %s | %d | %d vizinhos | %d de outra UF\n", m[i].uf, m[i].nome,
                       m[i].codigo, g[i].qtd, vizinhosDeOutraUF(m, g, i));
            }
        }
    }

    for (int i = 0; i < n; i++) {
        free(g[i].itens);
    }
    free(g);
    free(m);
    return 0;
}
