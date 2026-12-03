/*
 * Questao 8 - Caixeiro viajante com municipios do RN iniciados por A ou B.
 *
 * Grafo completo com 19 municipios; peso = distancia de Haversine (km).
 * Parte de Acari, visita todos exatamente uma vez e volta a Acari.
 *
 * Estrategia: programacao dinamica de Held-Karp (solucao EXATA).
 *   dp[mascara][j] = menor custo saindo de Acari, visitando exatamente o
 *   conjunto `mascara` (dos outros 18 municipios) e terminando em j.
 *   Custo: O(2^18 * 18 * 18) ~ 85 milhoes de operacoes; memoria ~ 40 MB.
 *
 * Esta versao NAO usa a API do IBGE: as coordenadas sao as da tabela do
 * enunciado (o proprio enunciado diz que foram obtidas com ibgeBuscarMunicipio).
 *
 * Saidas: tabela no terminal, rota.csv (para importar no Google My Maps)
 * e rota.svg (mapa gerado pelo proprio programa).
 *
 * Compilar:
 *   gcc -std=c11 -Wall -Wextra -Wpedantic questao8_sem_api.c -o questao8 -lm
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>


#define RAIO_TERRA_KM 6371.0
#define N 19 /* numero de municipios; indice 0 = Acari (origem) */

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    int codigo;
    const char *nome;
    double latitude;
    double longitude;
} Municipio;

/* Tabela do enunciado. O indice 0 precisa ser Acari (origem). */
static const Municipio cidades[N] = {
    {2400109, "Acari",             -6.423950, -36.639350},
    {2400208, "Assú",              -5.592250, -37.005600},
    {2400307, "Afonso Bezerra",    -5.484150, -36.650150},
    {2400406, "Água Nova",         -6.208850, -38.314950},
    {2400505, "Alexandria",        -6.365650, -37.984400},
    {2400604, "Almino Afonso",     -6.156850, -37.748900},
    {2400703, "Alto do Rodrigues", -5.342750, -36.687700},
    {2400802, "Angicos",           -5.642400, -36.516700},
    {2400901, "Antônio Martins",   -6.213250, -37.920050},
    {2401008, "Apodi",             -5.628800, -37.865950},
    {2401107, "Areia Branca",      -5.021650, -37.004300},
    {2401206, "Arez",              -6.195250, -35.204450},
    {2401404, "Baía Formosa",      -6.419300, -35.047900},
    {2401453, "Baraúna",           -5.081900, -37.627650},
    {2401503, "Barcelona",         -5.985350, -35.933300},
    {2401602, "Bento Fernandes",   -5.670900, -35.786900},
    {2401651, "Bodó",              -5.954100, -36.440700},
    {2401701, "Bom Jesus",         -6.005900, -35.593800},
    {2401800, "Brejinho",          -6.215850, -35.387900}};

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

/* Grava a rota em CSV (nome, latitude, longitude, ordem). */
static void gravarCsv(const char *arq, const Municipio *c, const int *ordem) {
    FILE *f = fopen(arq, "w");
    int i;
    if (f == NULL) {
        fprintf(stderr, "Aviso: nao consegui criar %s\n", arq);
        return;
    }
    fprintf(f, "ordem,nome,latitude,longitude\n");
    for (i = 0; i <= N; i++) {
        fprintf(f, "%d,\"%s\",%.6f,%.6f\n", i, c[ordem[i]].nome,
                c[ordem[i]].latitude, c[ordem[i]].longitude);
    }
    fclose(f);
}

/* Desenha a rota num SVG (projecao equiretangular simples). */
static void gravarSvg(const char *arq, const Municipio *c, const int *ordem,
                      double total) {
    FILE *f = fopen(arq, "w");
    double latMin = 1e9, latMax = -1e9, lonMin = 1e9, lonMax = -1e9;
    double larg = 1000.0, alt, escala, fator;
    const double margem = 110.0;
    int i;

    if (f == NULL) {
        fprintf(stderr, "Aviso: nao consegui criar %s\n", arq);
        return;
    }
    for (i = 0; i < N; i++) {
        if (c[i].latitude < latMin) latMin = c[i].latitude;
        if (c[i].latitude > latMax) latMax = c[i].latitude;
        if (c[i].longitude < lonMin) lonMin = c[i].longitude;
        if (c[i].longitude > lonMax) lonMax = c[i].longitude;
    }
    /* Corrige a distorcao: 1 grau de longitude e menor que 1 de latitude. */
    fator = cos(paraRadianos((latMin + latMax) / 2.0));
    escala = (larg - 2 * margem) / ((lonMax - lonMin) * fator);
    alt = (latMax - latMin) * escala + 2 * margem;

    fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    fprintf(f, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.0f\" height=\"%.0f\" "
               "viewBox=\"0 0 %.0f %.0f\" font-family=\"sans-serif\">\n", larg, alt, larg, alt);
    fprintf(f, "<rect width=\"100%%\" height=\"100%%\" fill=\"white\"/>\n");
    fprintf(f, "<text x=\"%.0f\" y=\"28\" font-size=\"16\" font-weight=\"bold\">"
               "Rota do caixeiro viajante a partir de Acari - %.2f km (linha reta)</text>\n",
            margem, total);

    /* trechos */
    for (i = 0; i < N; i++) {
        const Municipio *a = &c[ordem[i]], *b = &c[ordem[i + 1]];
        fprintf(f, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" "
                   "stroke=\"#2563eb\" stroke-width=\"1.8\"/>\n",
                margem + (a->longitude - lonMin) * fator * escala,
                margem + (latMax - a->latitude) * escala,
                margem + (b->longitude - lonMin) * fator * escala,
                margem + (latMax - b->latitude) * escala);
    }
    /* pontos e rotulos (numero = ordem de visita; Acari em vermelho) */
    for (i = 0; i < N; i++) {
        const Municipio *m = &c[ordem[i]];
        double x = margem + (m->longitude - lonMin) * fator * escala;
        double y = margem + (latMax - m->latitude) * escala;
        fprintf(f, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"5\" fill=\"%s\" stroke=\"white\"/>\n",
                x, y, i == 0 ? "#dc2626" : "#1e3a8a");
        fprintf(f, "<text x=\"%.1f\" y=\"%.1f\" font-size=\"11\" fill=\"#111\">%d %s</text>\n",
                x + 7, y - 6, i + 1, m->nome);
    }
    fprintf(f, "</svg>\n");
    fclose(f);
}

int main(void) {
    double d[N][N];
    double *dp = NULL;
    signed char *pai = NULL;
    int ordem[N + 1];
    int i, j, k, m = N - 1, retorno = 1;
    size_t mascara, nmasc, completa, nm;
    double melhor = INFINITY, cand, total = 0.0;
    int ultimo = -1;

    /* 1. Grafo completo: matriz de distancias */
    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            d[i][j] = (i == j) ? 0.0
                               : haversine(cidades[i].latitude, cidades[i].longitude,
                                           cidades[j].latitude, cidades[j].longitude);
        }
    }

    /* 2. Held-Karp. Os "outros" municipios sao os indices 1..18, que viram
     *    os bits 0..17 da mascara (bit j  <->  municipio j+1). */
    nmasc = (size_t)1 << m;
    completa = nmasc - 1;
    dp = malloc(nmasc * m * sizeof(double));
    pai = malloc(nmasc * m * sizeof(signed char));
    if (dp == NULL || pai == NULL) {
        fprintf(stderr, "Sem memoria.\n");
        goto limpeza;
    }
    for (mascara = 0; mascara < nmasc * m; mascara++) {
        dp[mascara] = INFINITY;
        pai[mascara] = -1;
    }
    for (j = 0; j < m; j++) {
        dp[((size_t)1 << j) * m + j] = d[0][j + 1]; /* Acari -> j direto */
    }
    for (mascara = 1; mascara < nmasc; mascara++) {
        for (j = 0; j < m; j++) {
            double atual;
            if (!(mascara >> j & 1)) continue;
            atual = dp[mascara * m + j];
            if (atual == INFINITY) continue;
            for (k = 0; k < m; k++) {
                if (mascara >> k & 1) continue;
                nm = mascara | ((size_t)1 << k);
                cand = atual + d[j + 1][k + 1];
                if (cand < dp[nm * m + k]) {
                    dp[nm * m + k] = cand;
                    pai[nm * m + k] = (signed char)j;
                }
            }
        }
    }

    /* 3. Fecha o ciclo: ultimo municipio -> Acari */
    for (j = 0; j < m; j++) {
        cand = dp[completa * m + j] + d[j + 1][0];
        if (cand < melhor) {
            melhor = cand;
            ultimo = j;
        }
    }

    /* 4. Reconstroi a ordem seguindo pai[] de tras para frente */
    ordem[0] = 0;
    ordem[N] = 0;
    mascara = completa;
    j = ultimo;
    for (i = N - 1; i >= 1; i--) {
        int anterior = pai[mascara * m + j];
        ordem[i] = j + 1;
        mascara &= ~((size_t)1 << j);
        j = anterior;
    }

    /* 5. Resultado */
    printf("Rota otima (exata) partindo de %s:\n\n", cidades[0].nome);
    printf("%3s  %-18s  %-18s %12s\n", "#", "De", "Para", "Trecho");
    printf("---------------------------------------------------------\n");
    for (i = 0; i < N; i++) {
        double trecho = d[ordem[i]][ordem[i + 1]];
        total += trecho;
        printf("%3d  %-18s  %-18s %9.2f km\n", i + 1, cidades[ordem[i]].nome,
               cidades[ordem[i + 1]].nome, trecho);
    }
    printf("---------------------------------------------------------\n");
    printf("Distancia total: %.2f km (linha reta, grande circulo)\n", total);
    printf("Obs.: nao e a distancia rodoviaria exibida pelo Google Maps.\n");

    gravarCsv("rota.csv", cidades, ordem);
    gravarSvg("rota.svg", cidades, ordem, total);
    printf("\nArquivos gerados: rota.csv (Google My Maps) e rota.svg (mapa).\n");
    retorno = 0;

limpeza:
    free(dp);
    free(pai);
    return retorno;
}
