#ifndef FORMATOS_PRESENTA_H
#define FORMATOS_PRESENTA_H

#include <string>
#include "presentacion.h"

namespace formatos {

// OpenDocument (ODP): diapositivas, cuadros de texto e imagenes (dentro del paquete).
bool guardarOdp(const Presentacion& p, const std::string& ruta, std::string& error);
bool abrirOdp(const std::string& ruta, Presentacion& p, std::string& error);
// PowerPoint (PPTX), solo lectura. "aviso" dice lo que no se pudo importar.
bool abrirPptx(const std::string& ruta, Presentacion& p, std::string& error, std::string& aviso);

}  // namespace formatos

#endif
