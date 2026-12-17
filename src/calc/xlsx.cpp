// Importar libros de Excel (.xlsx).
#include "formatos_calc.h"

namespace formatos {

bool abrirXlsx(const std::string&, Libro&, std::string& error, std::string&) {
    error = "Abrir archivos de Excel todavía no está disponible. Guárdalo como ODS o CSV.";
    return false;
}

}  // namespace formatos
