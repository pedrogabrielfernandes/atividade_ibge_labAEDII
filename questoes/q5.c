#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "ibge_api.h"

#define RAIO_TERRA_KM 6371.0
#define LIMITE_ARESTA_KM 20.0
#define COD_NATAL 2408102
#define COD_PAU_DOS_FERROS 2409407
#define COD_UF_RN 24

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    int *codigos;
    int qtd;
    int capacidade;
} ListaCodigos;

static double paraRadianos(double graus) { return graus * M_PI / 180.0; }

static double haversine(double lat1, double lon1, double lat2, double lon2) {
    double phi1 = paraRadianos(lat1);
    double phi2 = paraRadianos(lat2);
    double dPhi = phi2 - phi1;
    double dLambda = paraRadianos(lon2 - lon1);

    double a = pow(sin(dPhi / 2.0), 2) +
               cos(phi1) * cos(phi2) * pow(sin(dLambda / 2.0), 2);
    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
    return RAIO_TERRA_KM * c;
}

/* Callback: guarda so os codigos do RN. */
static int guardarSeRN(int codigo, const char *nome, void *contexto) {
    ListaCodigos *lista = (ListaCodigos *)contexto;
    (void)nome;

    if (codigo / 100000 != COD_UF_RN) {
        return 1;
    }
    if (lista->qtd == lista->capacidade) {
        int novaCap = lista->capacidade ? lista->capacidade * 2 : 256;
        int *novo = realloc(lista->codigos, novaCap * sizeof(int));
        if (novo == NULL) {
            return 0;
        }
        lista->codigos = novo;
        lista->capacidade = novaCap;
    }
    lista->codigos[lista->qtd++] = codigo;
    return 1;
}

/* Indice do municipio com esse codigo no vetor (ou -1). */
static int indicePorCodigo(const Municipio *cidades, int n, int codigo) {
    int i;
    for (i = 0; i < n; i++) {
        if (cidades[i].codigo == codigo) return i;
    }
    return -1;
}

/*
 * BFS a partir de `origem`. Preenche pai[] (predecessor de cada vertice no
 * caminho) e retorna 1 se `destino` foi alcancado, 0 caso contrario.
 * `peso` e a matriz de adjacencia: peso[i*n+j] > 0 significa aresta i-j.
 */
static int bfs(const double *peso, int n, int origem, int destino, int *pai) {
    int *fila = malloc(n * sizeof(int));
    char *visitado = calloc(n, sizeof(char));
    int ini = 0, fim = 0, u, v, achou = 0;

    if (fila == NULL || visitado == NULL) {
        free(fila);
        free(visitado);
        return -1;
    }
    for (v = 0; v < n; v++) pai[v] = -1;

    visitado[origem] = 1;
    fila[fim++] = origem;

    while (ini < fim && !achou) {
        u = fila[ini++];
        for (v = 0; v < n; v++) {
            if (peso[u * n + v] > 0.0 && !visitado[v]) {
                visitado[v] = 1;
                pai[v] = u;
                fila[fim++] = v;
                if (v == destino) {
                    achou = 1;
                    break;
                }
            }
        }
    }
    free(fila);
    free(visitado);
    return achou;
}

int main(void) {
    ListaCodigos lista = {NULL, 0, 0};
    Municipio *cidades;
    double *peso;
    int *pai, *caminho;
    IbgeStatus status;
    int n, i, j, arestas = 0;
    int iPDF, iNatal, achou, tam;
    double total = 0.0;

    /* 1. Codigos dos municipios do RN */
    status = ibgeListarMunicipios(guardarSeRN, &lista);
    if (status != IBGE_OK) {
        fprintf(stderr, "Erro ao listar municipios: %s\n", ibgeStatusMensagem(status));
        free(lista.codigos);
        return 1;
    }
    n = lista.qtd;
    printf("Municipios do RN (vertices): %d\n", n);

    cidades = malloc(n * sizeof(Municipio));
    peso = calloc((size_t)n * n, sizeof(double));
    pai = malloc(n * sizeof(int));
    caminho = malloc(n * sizeof(int));
    if (!cidades || !peso || !pai || !caminho) {
        fprintf(stderr, "Sem memoria.\n");
        return 1;
    }

    /* 2. Coordenadas de cada municipio. Se uma consulta falhar, aborta:
     *    um vertice faltando mudaria o grafo sem avisar. */
    for (i = 0; i < n; i++) {
        status = ibgeBuscarMunicipio(lista.codigos[i], &cidades[i]);
        if (status != IBGE_OK) {
            fprintf(stderr, "Erro no codigo %d: %s\n", lista.codigos[i],
                    ibgeStatusMensagem(status));
            return 1;
        }
    }

    /* 3. Arestas: distancia <= 20 km. Grafo nao direcionado => simetrica. */
    for (i = 0; i < n; i++) {
        for (j = i + 1; j < n; j++) {
            double d = haversine(cidades[i].latitude, cidades[i].longitude,
                                 cidades[j].latitude, cidades[j].longitude);
            if (d <= LIMITE_ARESTA_KM) {
                peso[i * n + j] = d;
                peso[j * n + i] = d;
                arestas++;
            }
        }
    }
    printf("Arestas (distancia <= %.0f km): %d\n\n", LIMITE_ARESTA_KM, arestas);

    /* 4. Origem e destino */
    iPDF = indicePorCodigo(cidades, n, COD_PAU_DOS_FERROS);
    iNatal = indicePorCodigo(cidades, n, COD_NATAL);
    if (iPDF < 0 || iNatal < 0) {
        fprintf(stderr, "Pau dos Ferros ou Natal nao encontrado na lista do RN.\n");
        return 1;
    }

    achou = bfs(peso, n, iPDF, iNatal, pai);
    if (achou < 0) {
        fprintf(stderr, "Sem memoria no BFS.\n");
        return 1;
    }

    /* 5. Resultado */
    if (!achou) {
        printf("NAO existe rota entre %s e %s.\n", cidades[iPDF].nome, cidades[iNatal].nome);
        printf("As conexoes de ate %.0f km nao sao suficientes para liga-las.\n",
               LIMITE_ARESTA_KM);
    } else {
        /* Reconstroi o caminho de tras para frente usando pai[]. */
        tam = 0;
        for (i = iNatal; i != -1; i = pai[i]) caminho[tam++] = i;

        printf("Existe rota entre %s e %s (%d cidades, %d trechos):\n\n",
               cidades[iPDF].nome, cidades[iNatal].nome, tam, tam - 1);
        for (i = tam - 1; i >= 0; i--) {
            printf("%2d. %s", tam - i, cidades[caminho[i]].nome);
            if (i > 0) {
                double d = peso[caminho[i] * n + caminho[i - 1]];
                total += d;
                printf("  -> (%.2f km)", d);
            }
            printf("\n");
        }
        printf("\nDistancia total ao longo desta rota: %.2f km\n", total);
        printf("Obs.: o BFS acha a rota com MENOS cidades, nao necessariamente a mais curta em km.\n");
    }

    free(lista.codigos);
    free(cidades);
    free(peso);
    free(pai);
    free(caminho);
    return 0;
}
