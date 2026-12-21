#ifndef UTF8_H
#define UTF8_H

#include <string>

// Texto Unicode en UTF-8, sin FLTK y sin depender del idioma del sistema.
//
// Todo el programa trabaja en UTF-8. Lo que llega de afuera (un .txt o un .csv
// de Windows, un XML con "&#0;") pasa por aqui para que ningun archivo guardado
// quede con bytes que otros programas rechazan.
namespace utf8 {

// ---- validar y convertir -------------------------------------------------------

bool valido(const std::string& s);
// valido() y sin nada de lo que sanear() quita: no hace falta sanearlo.
bool limpio(const std::string& s);
// Cambia cada secuencia invalida (bytes sueltos, sustitutos, formas largas) por
// U+FFFD, y los caracteres de control que no van en un documento (todos menos
// tab, salto de linea y retorno) por nada. Lo valido queda igual.
std::string sanear(const std::string& s);
// Agrega el caracter cp en UTF-8. Lo que sanear() quitaria (0 y otros controles,
// sustitutos, U+FFFE, mas alla de U+10FFFF) se omite.
void agregar(std::string& out, unsigned long cp);
// Copia a "out" el caracter que empieza en s[i], como lo haria sanear(): un
// byte invalido pasa a U+FFFD y un control se omite. Devuelve cuantos bytes uso.
size_t copiarCaracter(const std::string& s, size_t i, std::string& out);

// Como estaba escrito un archivo de texto.
enum Codificacion { UTF8, UTF8_BOM, UTF16LE, UTF16BE, CP1252 };
// Lo que tiene un .txt o un .csv, en UTF-8: reconoce el BOM de UTF-8 y de UTF-16,
// UTF-16 sin BOM (por los ceros) y si no es UTF-8 valido lo lee como Windows-1252
// (que incluye Latin-1). Los fines de linea quedan como estaban.
std::string deArchivo(const std::string& bytes, Codificacion& cod);
std::string deArchivo(const std::string& bytes);
// De vuelta a la codificacion original. En Windows-1252, lo que no existe ahi
// queda como '?' y "perdido" se pone en true.
std::string aArchivo(const std::string& texto, Codificacion cod, bool& perdido);
std::string desdeCp1252(const std::string& bytes);

// Fines de linea: "\r\n" y "\r" solos pasan a "\n". Devuelve si habia "\r\n".
bool aSaltosUnix(std::string& s);
std::string aSaltosWindows(const std::string& s);

// ---- mayusculas, comparar y ordenar ---------------------------------------------

// Mayusculas y minusculas de ASCII, Latin-1 (á, ñ, ü...), Latin extendido A
// (ő, š, ł...), griego y cirilico. No cambian el largo en bytes: una posicion en
// el resultado vale para el original.
std::string mayusculas(std::string s);
std::string minusculas(std::string s);
bool igualesSinMayusculas(const std::string& a, const std::string& b);

// Clave para ordenar en español: sin mayusculas ni tildes (a = á = Á), con la ñ
// entre la n y la o. Las claves se comparan byte a byte.
std::string claveOrden(const std::string& s);
// Orden de textos como en las hojas de calculo en español: por claveOrden y, si
// empatan, por mayusculas (asi "a" y "á" son distintas pero vecinas, y "a" = "A").
// -1, 0 o 1.
int comparar(const std::string& a, const std::string& b);

}  // namespace utf8

#endif
