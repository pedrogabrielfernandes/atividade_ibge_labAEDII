/*
 * Questao 2 - Dez cidades mais proximas de Pau dos Ferros.
 *
 * Considera todos os municipios do RN (24), PB (25) e CE (23), calcula a
 * distancia de Haversine ate Pau dos Ferros, ordena e mostra os 10 menores
 * (sem incluir Pau dos Ferros).
 *
 * Compilar:
 *   gcc -std=c11 -Wall -Wextra -Wpedantic questao2.c -o questao2 \
 *       -I. -L. -libge -lm -Wl,-rpath,.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "ibge_api.h"

#define RAIO_TERRA_KM 6371.0
#define COD_PAU_DOS_FERROS 2409407
#define TOP 10

/* Codigos de UF (2 primeiros digitos do codigo IBGE). */
#define UF_CE 23
#define UF_RN 24
#define UF_PB 25

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Par municipio-distancia: e o que sera ordenado. */
typedef struct {
    int codigo;
    char nome[IBGE_NOME_TAMANHO];
    char uf[IBGE_SIGLA_UF_TAMANHO];
    double distancia;
} Par;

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

/* Callback: guarda so os codigos de RN, PB e CE. Retorna 1 para continuar
 * a listagem; retornar 0 a interrompe (e a lib devolve IBGE_ERRO_CALLBACK). */
static int guardarSeAlvo(int codigo, const char *nome, void *contexto) {
    ListaCodigos *lista = (ListaCodigos *)contexto;
    int uf = codigo / 100000;
    (void)nome;

    if (uf != UF_RN && uf != UF_PB && uf != UF_CE) {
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

/* Ordem crescente de distancia. */
static int comparar(const void *a, const void *b) {
    const Par *pa = (const Par *)a;
    const Par *pb = (const Par *)b;
    if (pa->distancia < pb->distancia) return -1;
    if (pa->distancia > pb->distancia) return 1;
    return 0;
}

int main(void) {
    ListaCodigos lista = {NULL, 0, 0};
    Par *pares = NULL;
    Municipio referencia, atual;
    IbgeStatus status;
    int qtdPares = 0, falhas = 0, i, limite, retorno = 1;

    /* 1. Cidade de referencia */
    status = ibgeBuscarMunicipio(COD_PAU_DOS_FERROS, &referencia);
    if (status != IBGE_OK) {
        fprintf(stderr, "Erro ao buscar Pau dos Ferros: %s\n", ibgeStatusMensagem(status));
        goto limpeza;
    }

    /* 2. Codigos de todos os municipios de RN, PB e CE */
    status = ibgeListarMunicipios(guardarSeAlvo, &lista);
    if (status != IBGE_OK) {
        fprintf(stderr, "Erro ao listar municipios: %s\n", ibgeStatusMensagem(status));
        goto limpeza;
    }
    if (lista.qtd <= 0) {
        fprintf(stderr, "Nenhum municipio de RN/PB/CE encontrado.\n");
        goto limpeza;
    }
    printf("Municipios considerados (RN + PB + CE): %d\n", lista.qtd);
    printf("(isso faz uma consulta por municipio e pode demorar)\n\n");

    pares = malloc(lista.qtd * sizeof(Par));
    if (pares == NULL) {
        fprintf(stderr, "Sem memoria.\n");
        goto limpeza;
    }

    /* 3. Distancia de cada municipio ate Pau dos Ferros */
    for (i = 0; i < lista.qtd; i++) {
        if (lista.codigos[i] == COD_PAU_DOS_FERROS) {
            continue; /* a referencia nao entra na lista */
        }
        status = ibgeBuscarMunicipio(lista.codigos[i], &atual);
        if (status != IBGE_OK) {
            fprintf(stderr, "Aviso: falha no codigo %d (%s).\n",
                    lista.codigos[i], ibgeStatusMensagem(status));
            falhas++;
            continue;
        }
        pares[qtdPares].codigo = atual.codigo;
        snprintf(pares[qtdPares].nome, IBGE_NOME_TAMANHO, "%s", atual.nome);
        snprintf(pares[qtdPares].uf, IBGE_SIGLA_UF_TAMANHO, "%s", atual.uf);
        pares[qtdPares].distancia = haversine(referencia.latitude, referencia.longitude,
                                              atual.latitude, atual.longitude);
        qtdPares++;
    }

    /* 4. Ordena e exibe os 10 primeiros */
    qsort(pares, qtdPares, sizeof(Par), comparar);

    limite = qtdPares < TOP ? qtdPares : TOP;
    printf("As %d cidades mais proximas de %s (distancia em linha reta):\n\n",
           limite, referencia.nome);
    printf("%3s  %-28s %-3s %-9s %12s\n", "#", "Municipio", "UF", "Codigo", "Distancia");
    printf("-------------------------------------------------------------------\n");
    for (i = 0; i < limite; i++) {
        printf("%3d  %-28s %-3s %-9d %9.2f km\n", i + 1, pares[i].nome,
               pares[i].uf, pares[i].codigo, pares[i].distancia);
    }

    if (falhas > 0) {
        printf("\nATENCAO: %d consulta(s) falharam; o ranking pode estar incompleto.\n", falhas);
    }
    retorno = 0;

limpeza:
    free(lista.codigos);
    free(pares);
    return retorno;
}
