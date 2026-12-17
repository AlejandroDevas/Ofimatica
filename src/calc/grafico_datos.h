#ifndef GRAFICO_DATOS_H
#define GRAFICO_DATOS_H

#include <string>
#include <vector>
#include "libro.h"

// Lo que se grafica de un rango (sin FLTK): una serie por columna. Si la primera
// columna es texto, son las etiquetas del eje; si la primera fila es texto, son
// los nombres de las series.
struct DatosGrafico {
    struct Serie { std::string nombre; std::vector<double> valores; };
    std::vector<std::string> etiquetas;
    std::vector<Serie> series;
    std::string error;   // vacio si se puede graficar

    static const int MAX_PUNTOS = 2000;
    static DatosGrafico deRango(Libro& libro, int h, int f1, int c1, int f2, int c2);
};

// Marcas "redondas" para el eje: 0, 25, 50, 75, 100...
void escalaEje(double minimo, double maximo, double& desde, double& hasta, double& paso);

#endif
