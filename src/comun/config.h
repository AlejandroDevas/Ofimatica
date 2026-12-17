#ifndef CONFIG_H
#define CONFIG_H

#include <map>
#include <string>
#include <vector>

// Preferencias compartidas por todos los modulos, en ~/.config/mi_ofimatica/config.ini
// (lineas "clave=valor"; las claves llevan el modulo como prefijo: "texto.fuente").
//
// Varios programas pueden estar abiertos a la vez: cada cambio relee el archivo,
// aplica el cambio y lo vuelve a escribir, asi no se pisan entre ellos.
class Config {
public:
    static Config& global();

    std::string texto(const std::string& clave, const std::string& defecto = "") const;
    int entero(const std::string& clave, int defecto) const;
    void poner(const std::string& clave, const std::string& valor);
    void ponerEntero(const std::string& clave, int valor) { poner(clave, std::to_string(valor)); }

    // Archivos recientes (todos los modulos comparten la lista; el mas nuevo primero).
    static const int MAX_RECIENTES = 10;
    std::vector<std::string> recientes() const;
    void agregarReciente(const std::string& ruta);
    void quitarReciente(const std::string& ruta);

    // Para pruebas: usar otro archivo.
    explicit Config(const std::string& ruta);

private:
    std::string ruta_;
    std::map<std::string, std::string> valores_;

    void cargar();
    void guardar() const;
    void ponerRecientes(const std::vector<std::string>& lista);
};

#endif
