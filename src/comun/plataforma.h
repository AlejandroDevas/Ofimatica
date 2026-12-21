#ifndef PLATAFORMA_H
#define PLATAFORMA_H

#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

// Lo que cambia entre Linux y Windows, en un solo lugar (sin FLTK). Todas las
// rutas van y vienen en UTF-8; en Windows se aceptan "/" y "\" como separador.
namespace plataforma {

bool esSeparador(char c);                       // '/' (y '\' en Windows)

// Fechas
void tiempoLocal(std::time_t t, std::tm& r);    // localtime_r
void tiempoUtc(std::time_t t, std::tm& r);      // gmtime_r
std::time_t desdeUtc(std::tm& t);               // timegm

// Procesos
int pid();
bool procesoVivo(int pid);
std::string rutaEjecutable();                   // del programa en curso
// Abre el programa con los argumentos y termina este proceso (execv en Linux).
// Solo vuelve si no pudo: false.
bool reemplazarPor(const std::string& programa, const std::vector<std::string>& args);
// Abre el programa en otro proceso, sin esperar a que termine (para abrir otra
// ventana). args[0] es el nombre del programa, como en execv.
bool lanzar(const std::string& programa, const std::vector<std::string>& args);
// En Windows argv no viene en UTF-8: lo reemplaza por la version UTF-8.
void argumentosUtf8(int& argc, char**& argv);

// Bibliotecas que se cargan si estan (Hunspell)
void* abrirBiblioteca(const char* nombre);
void* simbolo(void* biblioteca, const char* nombre);
void cerrarBiblioteca(void* biblioteca);

// Carpetas
std::vector<std::string> listar(const std::string& dir);   // nombres, sin "." ni ".."
std::string dirTemporal();                                  // /tmp o %TEMP%
std::string crearDirTemporal(const std::string& prefijo);   // mkdtemp
std::string dirActual();
std::string variable(const char* nombre);                   // getenv en UTF-8 ("" si no esta)

// Archivos con nombre UTF-8 (en Windows fopen no lo entiende)
std::FILE* abrir(const std::string& ruta, const char* modo);
bool sincronizar(std::FILE* f);                              // fsync
bool reemplazar(const std::string& de, const std::string& a);   // rename, aunque "a" exista
bool borrar(const std::string& ruta);
bool crearDirectorio(const std::string& ruta);              // true tambien si ya existia
bool info(const std::string& ruta, long long* tamano);      // stat

}  // namespace plataforma

#endif
