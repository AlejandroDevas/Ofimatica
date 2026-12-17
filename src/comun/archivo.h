#ifndef ARCHIVO_H
#define ARCHIVO_H

#include <string>

// Lectura y escritura de archivos completos, sin FLTK.
namespace archivo {

bool leer(const std::string& ruta, std::string& datos);

// Escribe primero en "ruta.tmp~" y luego renombra: si se corta la luz a mitad
// de camino (comun en laptops con bateria vieja) el archivo anterior queda intacto.
bool escribir(const std::string& ruta, const std::string& datos);

bool existe(const std::string& ruta);
long long tamano(const std::string& ruta);   // en bytes; -1 si no existe
bool borrar(const std::string& ruta);
bool crearDirectorios(const std::string& ruta);   // como mkdir -p

std::string absoluta(const std::string& ruta);    // "datos/a.ods" -> "/home/yo/datos/a.ods"
std::string nombre(const std::string& ruta);       // "/a/b/c.odt" -> "c.odt"
std::string directorio(const std::string& ruta);   // "/a/b/c.odt" -> "/a/b"
std::string extension(const std::string& ruta);    // "/a/b/c.ODT" -> "odt" (minusculas)
std::string cambiarExtension(const std::string& ruta, const std::string& ext);

std::string dirConfig();   // ~/.config/mi_ofimatica   (respeta XDG_CONFIG_HOME)
std::string dirDatos();    // ~/.local/share/mi_ofimatica (respeta XDG_DATA_HOME)

}  // namespace archivo

#endif
