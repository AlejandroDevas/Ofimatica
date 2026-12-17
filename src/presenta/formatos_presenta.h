#ifndef FORMATOS_PRESENTA_H
#define FORMATOS_PRESENTA_H

#include <string>
#include "presentacion.h"

namespace formatos {

// OpenDocument (ODP): diapositivas, cuadros de texto e imagenes (dentro del paquete).
bool guardarOdp(const Presentacion& p, const std::string& ruta, std::string& error);
bool abrirOdp(const std::string& ruta, Presentacion& p, std::string& error);

}  // namespace formatos

#endif
