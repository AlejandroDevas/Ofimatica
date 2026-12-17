#ifndef JPEG_H
#define JPEG_H

#include <string>

// Codifica pixeles a JPEG con libjpeg (la misma que FLTK ya usa para leerlos).
// canales: 1 (gris), 3 (RGB) o 4 (RGBA: la transparencia se pierde). "salto" es
// el largo de una linea en bytes (0: ancho * canales). calidad: 1..100.
namespace jpeg {

bool codificar(const unsigned char* px, int w, int h, int canales, int salto, int calidad, std::string& out);

}  // namespace jpeg

#endif
