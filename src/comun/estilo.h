#ifndef ESTILO_H
#define ESTILO_H

#include <FL/Enumerations.H>

// Aspecto comun a todos los programas: tema de FLTK, colores, dialogos en
// español e icono de la ventana. Cada main() lo llama antes de crear ventanas.
namespace estilo_visual {

enum Modulo { LANZADOR, TEXTO, CALC, PRESENTA };

void aplicar(Modulo m);
Fl_Color colorDe(Modulo m);   // el color de cada programa (iconos, lanzador)

}  // namespace estilo_visual

#endif
