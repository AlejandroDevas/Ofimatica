#ifndef IMPRESION_CALC_H
#define IMPRESION_CALC_H

#include <string>
#include "libro.h"

// Imprime o exporta a PDF el area usada de una hoja: cuadricula con los anchos de
// columna de la hoja (escalados), formatos y numero de pagina. Si no cabe a lo
// ancho, se parte en paginas: primero hacia abajo y luego a la derecha.
namespace impresion_calc {

bool imprimir(Libro& libro, int hoja, std::string& error);
// false sin error si el usuario cancelo.
bool exportarPdf(Libro& libro, int hoja, const std::string& nombreSugerido, std::string& error);
bool exportarPdfA(Libro& libro, int hoja, const std::string& ruta, std::string& error);   // sin dialogos

}  // namespace impresion_calc

#endif
