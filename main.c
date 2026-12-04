/* Natal 2408102
 * Mossoró 2408003
 * Parnamirim 2403251
 * São Gonçalo do Amarante
 * Macaiba 2407104
 * Ceara-Mirim 2402600
 * Extremoz 2403608
 * Caicó 2402006
 * Assu 2400208
 * São José do Mipibu 2412203
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>


#define RAIO_TERRA_KM 6371.0
#define N 10
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    int codigo;
    const char *nome;
    double latitude;
    double longitude;
} Municipio;

static double paraRadianos(double graus) { return graus * M_PI / 180.0; }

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

int main() {
  Municipio Natal; // Guarda os dados consultados.
  Municipio Mossoro; // Guarda os dados consultados.
  Municipio Parnamirim; // Guarda os dados consultados.
  Municipio Saogoncalo
  ibge_status natal;
  ibge_status mossoro;
  ibge_status parnamirim
  ibge_status saogoncalo



  natal = ibgeBuscarMunicipio (2408102, &Natal);
  parnamirim = ibgeBuscarMunicipio (2403251, &Parnamirim);
  mossoro = ibgeBuscarMunicipio( 2408003, &Mossoro);
  saogoncalo = ibgeBuscarMunicipio ( 2412005, &Saogoncalo);
