#ifndef ODF_H
#define ODF_H

#include <functional>
#include <string>
#include <vector>
#include "xml.h"
#include "zip.h"

// Partes comunes de los formatos OpenDocument (ODT, ODS, ODP).
namespace odf {

extern const char* const MIME_TEXTO;         // application/vnd.oasis.opendocument.text
extern const char* const MIME_HOJA;          // ...spreadsheet
extern const char* const MIME_PRESENTACION;  // ...presentation

// Pone en el elemento abierto los xmlns:* de todos los prefijos que usamos.
void espaciosDeNombres(xml::Escritor& w);

// Escribe el paquete: mimetype (primero, sin comprimir), content.xml, styles.xml,
// meta.xml, el manifiesto y los archivos extra (imagenes...).
bool guardar(const std::string& ruta, const char* mime, const std::string& content,
             const std::string& styles, const std::vector<zip::Entrada>& extras, std::string& error);

// Si esta puesta, guardar() no comprime ni escribe: le pasa las partes del paquete
// (ruta incluida) y devuelve true. La usa el autoguardado para comprimir y escribir
// en otro hilo, sin congelar la ventana. Solo se toca desde el hilo de la interfaz.
extern std::function<void(const std::string& ruta, std::vector<zip::Entrada> partes)> alEmpaquetar;

// Abre el paquete y analiza content.xml y styles.xml (si esta).
// mimePrefijo: por ejemplo MIME_TEXTO; acepta tambien las variantes de plantilla.
bool abrir(const std::string& ruta, const char* mime, zip::Lector& paquete,
           xml::Nodo& content, xml::Nodo& styles, std::string& error);

// "2.5cm", "12pt", "1in", "10mm", "0.5pc" -> puntos (1/72 de pulgada). Sin unidad: puntos.
double aPuntos(const std::string& medida);
std::string cm(double puntos);   // puntos -> "1.234cm"
// "#RRGGBB" <-> 0xRRGGBB; lo que no sea un color ("transparent", vacio) da -1
std::string color(long c);
long colorDe(const std::string& s);

}  // namespace odf

#endif
