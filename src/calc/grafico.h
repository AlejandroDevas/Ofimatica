#ifndef GRAFICO_H
#define GRAFICO_H

#include <string>
#include "grafico_datos.h"

// Ventana con el grafico de un rango: barras, lineas o pastel, y guardar como PNG o PDF.
namespace grafico {

enum Tipo { BARRAS, LINEAS, PASTEL };

void mostrar(const DatosGrafico& d, const std::string& titulo);
// Dibuja en el dispositivo actual (pantalla, imagen o PDF).
void dibujar(const DatosGrafico& d, Tipo t, const std::string& titulo, int x, int y, int w, int h);

}  // namespace grafico

#endif
