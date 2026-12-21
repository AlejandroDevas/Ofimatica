#ifndef IMPRESION_H
#define IMPRESION_H

#include <string>
#include <FL/Enumerations.H>
#include "doc_texto.h"

// Imprime el documento o lo exporta a PDF, con paginado propio: titulos con su
// tamano real, listas con sangria (viñetas y numeradas), negrita/cursiva/subrayado
// y numero de pagina al pie si doc.numerosPagina.
// familia: FL_HELVETICA, FL_TIMES o FL_COURIER.
namespace impresion {

bool imprimir(const DocTexto& doc, Fl_Font familia, std::string& error);
// Devuelve false sin error si el usuario cancelo.
bool exportarPdf(const DocTexto& doc, Fl_Font familia, const std::string& nombreSugerido, std::string& error);
// Sin dialogos (tamano Carta), para la linea de comandos: mi_ofimatica_texto --pdf entrada salida.pdf
bool exportarPdfA(const DocTexto& doc, Fl_Font familia, const std::string& ruta, std::string& error);

}  // namespace impresion

#endif
