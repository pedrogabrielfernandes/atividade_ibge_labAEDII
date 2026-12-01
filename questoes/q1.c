#include <errno.h>  // Erros de conversão.
#include <limits.h> // Limites de inteiros.
#include <stdio.h>  // Entrada e saída.
#include <stdlib.h> // Conversão numérica.
#include <math.h>

#include "ibge_api.h" // Interface da biblioteca.

#define CodigoPDF 2409407
#define CodigoMossoro 2408003
#define PI 3.14159265
#define Raio 6371.0

int main() {
  Municipio PauDosFerros; // Guarda os dados consultados.
  Municipio Mossoro; // Guarda os dados consultados.
  IbgeStatus pdf;   // Guarda o resultado.
  IbgeStatus mossoro;   // Guarda o resultado.

  pdf = ibgeBuscarMunicipio(CodigoPDF, &PauDosFerros);
  mossoro = ibgeBuscarMunicipio(CodigoMossoro, &Mossoro);

  if (CodigoPDF != IBGE_OK) {
      printf("erro no código do IBGE de %s")
  }

  printf("Municipio: %s\n", PauDosFerros.nome);
  printf("Código: %d\n", CodigoPDF);
  printf("latitute %.6f\n", PauDosFerros.latitude);
  printf("longitude %.6f\n", PauDosFerros.longitude);
  printf("\n");
  printf("Municipio: %s\n", Mossoro.nome);
  printf("Código: %d\n", CodigoMossoro);
  printf("latitute %.6f\n", Mossoro.latitude);
  printf("longitude %.6f\n", Mossoro.longitude);
  printf("\n");

  double fi_PDF = PauDosFerros.latitude  * (PI/180.0);
  double lambda_PDF = PauDosFerros.longitude * (PI/180.0);
  double fi_Mossoro = Mossoro.latitude  * (PI/180.0);
  double lambda_Mossoro = Mossoro.longitude * (PI/180.0);

  double DeltaFi = fi_Mossoro - fi_PDF;
  double DeltaLambda = lambda_Mossoro - lambda_PDF;

  double alpha = pow(sin(DeltaFi/2), 2) + cos(fi_PDF) * cos(fi_Mossoro) * pow(sin(DeltaLambda/2), 2);

  if (alpha > 1.0) alpha = 1.0
  if (alpha < 0.0) alpha = 0.0

  double c = 2.0 * atan2(sqrt(alpha), sqrt(1-alpha));
  double Distancia = Raio  * c;

  printf("a distância em linha reta entre Pau dos Ferros e Mossoró é: %.6fKM\n", Distancia);
 }
