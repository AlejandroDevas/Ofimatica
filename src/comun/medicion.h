#ifndef MEDICION_H
#define MEDICION_H

// Si la variable de entorno MI_OFIMATICA_MEDIR esta definida, el programa
// imprime cuanto tardo desde que el sistema lo lanzo hasta mostrar su ventana
// y su memoria maxima (RSS), y se cierra solo. Lo usa scripts/medir.sh.
// Llamar justo despues de mostrar la ventana principal.
void medirArranqueSiSePide();

#endif
