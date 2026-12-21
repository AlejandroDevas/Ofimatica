#ifndef ORTOGRAFIA_H
#define ORTOGRAFIA_H

#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include <FL/Fl_Text_Buffer.H>
#include "area_texto.h"
#include "corrector.h"

// Corrector ortografico opcional. Carga libhunspell con dlopen solo cuando el
// usuario lo activa: si no esta instalada, el programa funciona igual y avisa
// como instalarla. Las palabras mal escritas se marcan en el buffer de estilos
// (subrayado rojo punteado); la revision va por partes para no trabar la ventana.
class Ortografia {
public:
    Ortografia(AreaTexto* vista, Fl_Text_Buffer* estilos);
    ~Ortografia();

    // cargar: Hunspell y el diccionario personal, sin marcar nada (para el dialogo).
    bool cargar();           // false si no hay biblioteca o diccionario (ver error())
    bool activar();          // cargar y subrayar los errores
    void desactivar();       // quita las marcas (y descarga Hunspell si nadie lo usa)
    bool activa() const { return marcando_; }
    void retener(bool si);   // el dialogo de revisar lo esta usando: no descargar
    const std::string& error() const { return error_; }

    void revisarTodo();
    void cambio(int pos, int nInsertados);   // revisar de nuevo la zona editada

    // Para el menu del clic derecho: la palabra mal escrita en pos (o que termina
    // ahi), con sus bytes [ini, fin) en el buffer.
    bool errorEn(int pos, int& ini, int& fin, std::string& palabra) const;
    std::vector<std::string> sugerencias(const std::string& palabra) const { return hunspell_.sugerencias(palabra); }
    bool bien(const std::string& palabra) const;   // con cache: las palabras se repiten mucho
    // El primer error que empieza en [desde, hasta) del buffer.
    bool siguienteError(int desde, int hasta, int& ini, int& fin, std::string& palabra) const;
    // La palabra pasa a estar bien: guardada en el diccionario personal
    // (~/.config/mi_ofimatica/diccionario_personal.txt) o solo hasta cerrar el programa.
    void agregar(const std::string& palabra, bool guardar);
    static std::string rutaDiccionario();

private:
    AreaTexto* vista_;
    Fl_Text_Buffer* estilos_;
    Hunspell hunspell_;
    std::string error_;
    int pendienteIni_ = -1, pendienteFin_ = -1;   // zona que falta revisar
    std::set<std::string> omitidas_;   // "Omitir todas": vuelven a valer si se reactiva
    bool marcando_ = false;
    bool retenido_ = false;
    mutable std::unordered_map<std::string, bool> cache_;

    static void cb_trabajar(void* v);
    void pendiente(int ini, int fin);
    void revisarRango(int ini, int fin);
    void marcar(int ini, int fin, bool error);
};

#endif
