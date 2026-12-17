#ifndef CORRECTOR_H
#define CORRECTOR_H

#include <cstddef>
#include <functional>
#include <string>

// La parte del corrector que no depende de FLTK (para poder probarla):
// separar palabras de un texto UTF-8 y preguntarle a Hunspell.
namespace corrector {

// Llama a fn(inicio, fin) con los bytes de cada palabra a revisar. Una palabra
// es una racha de letras (de cualquier alfabeto, con tildes) y apostrofos entre
// letras; los signos como ¿ ¡ « » — “ ” la cortan. Las que tienen cifras
// ("3er", "MP3") o una sola letra no se devuelven.
void palabras(const std::string& t, const std::function<void(size_t, size_t)>& fn);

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

private:
    void* biblioteca_ = nullptr;
    void* manejador_ = nullptr;
    void* (*crear_)(const char*, const char*) = nullptr;
    int (*revisar_)(void*, const char*) = nullptr;
    void (*destruir_)(void*) = nullptr;
    bool latin1_ = false;
    std::string diccionario_;
};

#endif
