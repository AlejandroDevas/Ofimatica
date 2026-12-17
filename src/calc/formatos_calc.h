#ifndef FORMATOS_CALC_H
#define FORMATOS_CALC_H

#include <string>
#include "libro.h"

// Lectura y escritura del libro en formatos de archivo (sin FLTK).
namespace formatos {

// OpenDocument (ODS): todas las hojas, formulas, formatos de celda y anchos.
bool guardarOds(Libro& libro, const std::string& ruta, std::string& error);
// En "aviso" queda un mensaje si algo no se pudo leer del todo (celdas fuera de la hoja...).
bool abrirOds(const std::string& ruta, Libro& libro, std::string& error, std::string& aviso);

// Excel (.xlsx): solo lectura.
bool abrirXlsx(const std::string& ruta, Libro& libro, std::string& error, std::string& aviso);

}  // namespace formatos

#endif
