/*
 * Questão 6 - Menor rota por distância (Dijkstra)
 *
 * Vértices: municípios do RN, CE e PB.
 * Arestas:  duas cidades são ligadas quando a distância de Haversine entre
 *           elas é <= LIMITE_KM (30 km). O peso da aresta é essa distância.
 * Objetivo: menor rota entre Pau dos Ferros/RN e João Pessoa/PB.
 *
 * Compilação (a partir da raiz do projeto):
 *   gcc -std=c11 -Wall -Wextra -Wpedantic -Iinclude src/questao6.c \
 *     -Llib -libge -lm -Wl,-rpath,'$ORIGIN/../lib' -o build/questao6
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ibge_api.h"

#define RAIO_TERRA_KM 6371.0
#ifndef LIMITE_KM
#define LIMITE_KM 30.0 /* pode ser trocado na compilação: -DLIMITE_KM=40 */
#endif
#define COD_ORIGEM 2409407  /* Pau dos Ferros/RN */
#define COD_DESTINO 2507507 /* João Pessoa/PB */
#define ARQUIVO_CACHE "municipios_cache.csv"
#define TENTATIVAS 3

/* M_PI não existe em C11 estrito, por isso definimos o valor aqui. */
static const double PI = 3.14159265358979323846;

/* ---------- Estruturas ---------- */

/* Uma aresta que sai de um vértice: para onde vai e quanto pesa (km). */
typedef struct {
    int destino;
    double peso;
} Aresta;

/* Lista de adjacência de um vértice (vetor dinâmico de arestas). */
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

/* Os 2 primeiros dígitos do código IBGE identificam o estado:
 * 23 = CE, 24 = RN, 25 = PB. */
static int estadoDoGrupo(int codigo) {
    int uf = codigo / 100000;
    return uf == 23 || uf == 24 || uf == 25;
}

/* ---------- Leitura dos dados (API do IBGE ou cache) ---------- */

/* Callback da ibgeListarMunicipios: guarda só os códigos de RN, CE e PB. */
static int coletarCodigo(int codigo, const char *nome, void *contexto) {
    VetorInt *v = contexto;
    (void)nome;

    if (!estadoDoGrupo(codigo)) {
        return 1; /* ignora outros estados, mas continua a listagem */
    }
    if (v->qtd == v->cap) {
        int novaCap = v->cap ? v->cap * 2 : 64;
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

/* Consulta a API: lista os códigos e depois busca cada município. */
static int carregarDaApi(Municipio **lista, int *n) {
    VetorInt codigos = {NULL, 0, 0};
    IbgeStatus st = ibgeListarMunicipios(coletarCodigo, &codigos);
    if (st != IBGE_OK || codigos.qtd == 0) {
        fprintf(stderr, "Erro ao listar municípios: %s\n", ibgeStatusMensagem(st));
        free(codigos.itens);
        return 0;
    }

    Municipio *v = malloc((size_t)codigos.qtd * sizeof(Municipio));
    if (v == NULL) {
        free(codigos.itens);
        return 0;
    }

    int qtd = 0;
    for (int i = 0; i < codigos.qtd; i++) {
        IbgeStatus s = IBGE_ERRO_CONEXAO;
        for (int t = 0; t < TENTATIVAS && s != IBGE_OK; t++) {
            s = ibgeBuscarMunicipio(codigos.itens[i], &v[qtd]);
        }
        if (s != IBGE_OK) {
            fprintf(stderr, "Aviso: município %d ignorado (%s)\n", codigos.itens[i],
                    ibgeStatusMensagem(s));
            continue;
        }
        qtd++;
        if (qtd % 25 == 0) {
            fprintf(stderr, "Consultados %d/%d municípios...\n", qtd, codigos.qtd);
        }
    }

    free(codigos.itens);
    *lista = v;
    *n = qtd;
    return qtd > 0;
}

/* Salva só o necessário (código, nome, UF, coordenadas) para não repetir
 * centenas de consultas à internet a cada execução. */
static void salvarCache(const Municipio *v, int n) {
    FILE *f = fopen(ARQUIVO_CACHE, "w");
    if (f == NULL) {
        return;
    }
    for (int i = 0; i < n; i++) {
        fprintf(f, "%d;%s;%s;%.6f;%.6f\n", v[i].codigo, v[i].nome, v[i].uf, v[i].latitude,
                v[i].longitude);
    }
    fclose(f);
}

static int carregarCache(Municipio **lista, int *n) {
    FILE *f = fopen(ARQUIVO_CACHE, "r");
    if (f == NULL) {
        return 0;
    }

    int cap = 64, qtd = 0;
    Municipio *v = malloc((size_t)cap * sizeof(Municipio));
    Municipio m;
    memset(&m, 0, sizeof m);

    while (v != NULL && fscanf(f, "%d;%127[^;];%2[^;];%lf;%lf\n", &m.codigo, m.nome, m.uf,
                               &m.latitude, &m.longitude) == 5) {
        if (qtd == cap) {
            Municipio *novo = realloc(v, (size_t)cap * 2 * sizeof(Municipio));
            if (novo == NULL) {
                break;
            }
            v = novo;
            cap *= 2;
        }
        v[qtd++] = m;
    }
    fclose(f);

    if (v == NULL || qtd == 0) {
        free(v);
        return 0;
    }
    *lista = v;
    *n = qtd;
    return 1;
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

/* ---------- Dijkstra ---------- */

/* Versão simples, O(V^2): a cada passo escolhe o vértice não visitado com
 * menor distância. pai[] guarda o caminho para reconstruir a rota. */
static int dijkstra(const ListaAdj *g, int n, int origem, double *dist, int *pai) {
    char *visitado = calloc((size_t)n, 1);
    if (visitado == NULL) {
        return 0;
    }
    for (int i = 0; i < n; i++) {
        dist[i] = INFINITY;
        pai[i] = -1;
    }
    dist[origem] = 0.0;

    for (int passo = 0; passo < n; passo++) {
        int u = -1;
        for (int i = 0; i < n; i++) {
            if (!visitado[i] && dist[i] < INFINITY && (u == -1 || dist[i] < dist[u])) {
                u = i;
            }
        }
        if (u == -1) {
            break; /* o que sobrou é inalcançável */
        }
        visitado[u] = 1;

        for (int k = 0; k < g[u].qtd; k++) {
            int v = g[u].itens[k].destino;
            double novo = dist[u] + g[u].itens[k].peso;
            if (novo < dist[v]) {
                dist[v] = novo;
                pai[v] = u;
            }
        }
    }
    free(visitado);
    return 1;
}

/* Menor limite de aresta que tornaria a rota possível.
 * É o "caminho de gargalo": o custo de um caminho passa a ser a MAIOR aresta
 * dele, e buscamos o caminho que minimiza isso (Dijkstra com max no lugar de
 * soma), considerando o grafo completo. */
static double limiteMinimo(const Municipio *m, int n, int origem, int destino) {
    double *gargalo = malloc((size_t)n * sizeof(double));
    char *visitado = calloc((size_t)n, 1);
    double resultado = -1.0;

    if (gargalo != NULL && visitado != NULL) {
        for (int i = 0; i < n; i++) {
            gargalo[i] = INFINITY;
        }
        gargalo[origem] = 0.0;

        for (int passo = 0; passo < n; passo++) {
            int u = -1;
            for (int i = 0; i < n; i++) {
                if (!visitado[i] && (u == -1 || gargalo[i] < gargalo[u])) {
                    u = i;
                }
            }
            visitado[u] = 1;
            for (int v = 0; v < n; v++) {
                if (visitado[v]) {
                    continue;
                }
                double d = distanciaEntre(&m[u], &m[v]);
                double custo = d > gargalo[u] ? d : gargalo[u];
                if (custo < gargalo[v]) {
                    gargalo[v] = custo;
                }
            }
        }
        resultado = gargalo[destino];
    }
    free(gargalo);
    free(visitado);
    return resultado;
}

/* ---------- Saída ---------- */

static void imprimirRota(const Municipio *m, int n, const double *dist, const int *pai,
                         int destino) {
    int *caminho = malloc((size_t)n * sizeof(int));
    if (caminho == NULL) {
        return;
    }
    int tam = 0;
    for (int v = destino; v != -1; v = pai[v]) {
        caminho[tam++] = v;
    }

    printf("Rota encontrada (%d municípios, %d trechos):\n", tam, tam - 1);
    int passo = 1;
    for (int i = tam - 1; i > 0; i--) {
        const Municipio *a = &m[caminho[i]];
        const Municipio *b = &m[caminho[i - 1]];
        printf("%3d. %s/%s -> %s/%s : %6.2f km\n", passo++, a->nome, a->uf, b->nome, b->uf,
               distanciaEntre(a, b));
    }
    printf("Distância total pela rota: %.2f km\n", dist[destino]);
    free(caminho);
}

static int indicePorCodigo(const Municipio *m, int n, int codigo) {
    for (int i = 0; i < n; i++) {
        if (m[i].codigo == codigo) {
            return i;
        }
    }
    return -1;
}

int main(void) {
    Municipio *m = NULL;
    int n = 0;

    if (carregarCache(&m, &n)) {
        printf("Dados lidos do cache (%s).\n", ARQUIVO_CACHE);
    } else {
        printf("Consultando a API do IBGE (pode demorar)...\n");
        if (!carregarDaApi(&m, &n)) {
            return 1;
        }
        salvarCache(m, n);
    }

    int origem = indicePorCodigo(m, n, COD_ORIGEM);
    int destino = indicePorCodigo(m, n, COD_DESTINO);
    if (origem == -1 || destino == -1) {
        fprintf(stderr, "Origem ou destino não encontrado nos dados.\n");
        free(m);
        return 1;
    }

    ListaAdj *g = calloc((size_t)n, sizeof(ListaAdj));
    double *dist = malloc((size_t)n * sizeof(double));
    int *pai = malloc((size_t)n * sizeof(int));
    if (g == NULL || dist == NULL || pai == NULL) {
        fprintf(stderr, "Sem memória.\n");
        return 1;
    }

    long ligacoes = construirGrafo(m, n, g);
    if (ligacoes < 0 || !dijkstra(g, n, origem, dist, pai)) {
        fprintf(stderr, "Erro ao construir o grafo.\n");
        return 1;
    }
    printf("Grafo: %d vértices, %ld arestas (limite de %.0f km).\n\n", n, ligacoes,
           (double)LIMITE_KM);

    printf("Origem:  %s/%s\nDestino: %s/%s\n\n", m[origem].nome, m[origem].uf, m[destino].nome,
           m[destino].uf);

    if (dist[destino] == INFINITY) {
        printf("Não existe rota com arestas de até %.0f km.\n", (double)LIMITE_KM);
        printf("Limite mínimo que tornaria a rota possível: %.2f km.\n",
               limiteMinimo(m, n, origem, destino));
    } else {
        imprimirRota(m, n, dist, pai, destino);
        printf("\nObs.: soma de distâncias em linha reta entre cidades vizinhas,\n"
               "não é a distância por rodovias.\n");
    }

    for (int i = 0; i < n; i++) {
        free(g[i].itens);
    }
    free(g);
    free(dist);
    free(pai);
    free(m);
    return 0;
}
