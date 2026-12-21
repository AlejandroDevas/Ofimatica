#ifndef CORRECTOR_H
#define CORRECTOR_H

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// La parte del corrector que no depende de FLTK (para poder probarla):
// separar palabras de un texto UTF-8 y preguntarle a Hunspell.
namespace corrector {

// Llama a fn(inicio, fin) con los bytes de cada palabra a revisar. Una palabra
// es una racha de letras (de cualquier alfabeto, con tildes) y apostrofos entre
// letras; los signos como ¿ ¡ « » — “ ” la cortan. Las que tienen cifras
// ("3er", "MP3") o una sola letra no se devuelven.
void palabras(const std::string& t, const std::function<void(size_t, size_t)>& fn);
// Igual, pero se detiene cuando fn devuelve false.
void recorrer(const std::string& t, const std::function<bool(size_t, size_t)>& fn);

// La primera palabra que empieza en desde o despues y que no esta bien.
bool siguienteError(const std::string& t, size_t desde, const std::function<bool(const std::string&)>& bien,
                    size_t& ini, size_t& fin);
// Donde empieza cada aparicion de la palabra entera (no dentro de otra).
std::vector<size_t> apariciones(const std::string& t, const std::string& palabra);

// La palabra (como la separa palabras()) que contiene el byte pos o termina justo
// en pos. false si ahi no hay ninguna.
bool palabraEn(const std::string& t, size_t pos, size_t& ini, size_t& fin);

// Diccionario personal: un archivo de texto con una palabra por linea (las vacias
// y las que empiezan con # no cuentan).
std::vector<std::string> palabrasDelDiccionario(const std::string& datos);
// El archivo con la palabra agregada al final (igual si ya estaba).
std::string conPalabra(const std::string& datos, const std::string& palabra);

}  // namespace corrector

// libhunspell cargada con dlopen (si no esta instalada, el programa sigue igual).
class Hunspell {
public:
    Hunspell() = default;
    ~Hunspell();
    Hunspell(const Hunspell&) = delete;
    Hunspell& operator=(const Hunspell&) = delete;

    // Carga la biblioteca y un diccionario: el preferido ("es_MX") o el primero en
    // español que haya. false con el motivo (y como instalarlo) en error.
    bool cargar(const std::string& preferido, std::string& error);
    void descargar();
    bool cargado() const { return manejador_ != nullptr; }
    const std::string& diccionario() const { return diccionario_; }   // "es_MX"

    // La palabra en UTF-8. Si el diccionario usa ISO-8859-1 se convierte.
    bool bien(const std::string& palabra) const;
    // Las primeras "maximo" palabras que propone Hunspell, en UTF-8.
    std::vector<std::string> sugerencias(const std::string& palabra, size_t maximo = 5) const;
    // La palabra pasa a estar bien mientras dure el programa (no se guarda).
    void agregar(const std::string& palabra);

private:
    void* biblioteca_ = nullptr;
    void* manejador_ = nullptr;
    void* (*crear_)(const char*, const char*) = nullptr;
    int (*revisar_)(void*, const char*) = nullptr;
    void (*destruir_)(void*) = nullptr;
    // opcionales: sin ellas no hay sugerencias o no se puede agregar
    int (*sugerir_)(void*, char***, const char*) = nullptr;
    void (*liberarLista_)(void*, char***, int) = nullptr;
    int (*agregar_)(void*, const char*) = nullptr;
    bool aLatin1(const std::string& utf8, std::string& l) const;   // false si no entra
    bool latin1_ = false;
    std::string diccionario_;
};

#endif
