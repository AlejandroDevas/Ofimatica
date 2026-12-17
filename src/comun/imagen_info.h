#ifndef IMAGEN_INFO_H
#define IMAGEN_INFO_H

#include <string>

// Ancho y alto de una imagen leidos de su cabecera, sin decodificarla (PNG, JPEG,
// GIF, BMP). Sirve para rechazar una imagen enorme antes de reservar su memoria.
namespace imagen_info {

const long long MAX_PIXELES = 24000000;   // 24 megapixeles: ~72 MB ya decodificada

bool dimensiones(const std::string& bytes, int& w, int& h);
// false si no se reconoce o es demasiado grande; en "error" dice por que.
bool aceptable(const std::string& bytes, std::string& error);

}  // namespace imagen_info

#endif
