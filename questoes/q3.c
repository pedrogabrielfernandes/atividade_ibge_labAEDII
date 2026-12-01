#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "ibge_api.h"

#define RAIO_TERRA_KM 6371.0
#define LIMITE_KM 100.0
#define COD_MOSSORO 2408003
#define COD_PAU_DOS_FERROS 2409407
#define COD_UF_RN 24 /* os 2 primeiros digitos do codigo IBGE sao a UF */

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Municipio que passou no filtro, com as duas distancias. */
typedef struct {
    int codigo;
    char nome[IBGE_NOME_TAMANHO];
    double distMossoro;
    double distPauDosFerros;
} Resultado;

/* Lista dinamica de codigos IBGE (preenchida pela callback). */
typedef struct {
    int *codigos;
    int qtd;
    int capacidade;
} ListaCodigos;

static double paraRadianos(double graus) { return graus * M_PI / 180.0; }

/* Distancia de grande circulo (Haversine), em km. */
static double haversine(double lat1, double lon1, double lat2, double lon2) {
    double phi1 = paraRadianos(lat1);
    double phi2 = paraRadianos(lat2);
    double dPhi = phi2 - phi1;
    double dLambda = paraRadianos(lon2 - lon1);

    double a = pow(sin(dPhi / 2.0), 2) + cos(phi1) * cos(phi2) * pow(sin(dLambda / 2.0), 2);
    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
    return RAIO_TERRA_KM * c;
}

/* Callback: guarda apenas os codigos dos municipios do RN. */
static int guardarSeRN(int codigo, const char *nome, void *contexto) {
    ListaCodigos *lista = (ListaCodigos *)contexto;
    (void)nome;

    if (codigo / 100000 != COD_UF_RN) {
        return 1; /* nao e do RN: ignora e continua */
    }
    if (lista->qtd == lista->capacidade) {
        int novaCap = lista->capacidade ? lista->capacidade * 2 : 256;
        int *novo = realloc(lista->codigos, novaCap * sizeof(int));
        if (novo == NULL) {
            return 0; /* sem memoria: interrompe a listagem */
        }
        lista->codigos = novo;
        lista->capacidade = novaCap;
    }
    lista->codigos[lista->qtd++] = codigo;
    return 1;
}

/* Ordena pela distancia ate Mossoro (crescente). */
static int comparar(const void *a, const void *b) {
    const Resultado *ra = (const Resultado *)a;
    const Resultado *rb = (const Resultado *)b;
    if (ra->distMossoro < rb->distMossoro) return -1;
    if (ra->distMossoro > rb->distMossoro) return 1;
    return 0;
}

int main(void) {
    Municipio mossoro, pauDosFerros, atual;
    ListaCodigos lista = {NULL, 0, 0};
    Resultado *resultados;
    int qtdResultados = 0;
    IbgeStatus status;
    int i;

    /* 1. Cidades de referencia */
    status = ibgeBuscarMunicipio(COD_MOSSORO, &mossoro);
    if (status != IBGE_OK) {
        fprintf(stderr, "Erro ao buscar Mossoro: %s\n", ibgeStatusMensagem(status));
        return 1;
    }
    status = ibgeBuscarMunicipio(COD_PAU_DOS_FERROS, &pauDosFerros);
    if (status != IBGE_OK) {
        fprintf(stderr, "Erro ao buscar Pau dos Ferros: %s\n", ibgeStatusMensagem(status));
        return 1;
    }

    /* 2. Codigos de todos os municipios do RN */
    status = ibgeListarMunicipios(guardarSeRN, &lista);
    if (status != IBGE_OK) {
        fprintf(stderr, "Erro ao listar municipios: %s\n", ibgeStatusMensagem(status));
        free(lista.codigos);
        return 1;
    }
    printf("Municipios do RN encontrados: %d\n\n", lista.qtd);

    resultados = malloc((lista.qtd > 0 ? lista.qtd : 1) * sizeof(Resultado));
    if (resultados == NULL) {
        fprintf(stderr, "Sem memoria.\n");
        free(lista.codigos);
        return 1;
    }

    /* 3. Para cada municipio: busca coordenadas, calcula as duas distancias
     *    e so guarda se AMBAS forem <= 100 km. */
    for (i = 0; i < lista.qtd; i++) {
        double dM, dP;

        status = ibgeBuscarMunicipio(lista.codigos[i], &atual);
        if (status != IBGE_OK) {
            fprintf(stderr, "Aviso: falha no codigo %d (%s). Ignorado.\n",
                    lista.codigos[i], ibgeStatusMensagem(status));
            continue;
        }

        dM = haversine(mossoro.latitude, mossoro.longitude,
                       atual.latitude, atual.longitude);
        dP = haversine(pauDosFerros.latitude, pauDosFerros.longitude,
                       atual.latitude, atual.longitude);

        if (dM <= LIMITE_KM && dP <= LIMITE_KM) {
            resultados[qtdResultados].codigo = atual.codigo;
            snprintf(resultados[qtdResultados].nome, IBGE_NOME_TAMANHO, "%s", atual.nome);
            resultados[qtdResultados].distMossoro = dM;
            resultados[qtdResultados].distPauDosFerros = dP;
            qtdResultados++;
        }
    }

    /* 4. Exibicao */
    qsort(resultados, qtdResultados, sizeof(Resultado), comparar);

    printf("Municipios a no maximo %.0f km de Mossoro E de Pau dos Ferros:\n\n", LIMITE_KM);
    printf("%-28s %16s %22s\n", "Municipio", "Dist. Mossoro", "Dist. Pau dos Ferros");
    printf("--------------------------------------------------------------------\n");
    for (i = 0; i < qtdResultados; i++) {
        printf("%-28s %13.2f km %19.2f km\n", resultados[i].nome,
               resultados[i].distMossoro, resultados[i].distPauDosFerros);
    }
    printf("\nTotal de municipios encontrados: %d\n", qtdResultados);

    free(resultados);
    free(lista.codigos);
    return 0;
}
