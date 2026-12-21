#ifndef DIALOGO_ORTOGRAFIA_H
#define DIALOGO_ORTOGRAFIA_H

#include <functional>
#include <string>
#include <FL/Fl_Button.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Output.H>
#include <FL/Fl_Window.H>
#include "area_texto.h"
#include "ortografia.h"

// Revisar la ortografia de todo el documento, palabra por palabra (F7, como en
// LibreOffice). Empieza en el cursor, sigue hasta el final y da la vuelta hasta
// donde empezo. No es modal: se puede corregir a mano con el dialogo abierto.
class DialogoOrtografia {
public:
    // reemplazar(ini, fin, nuevo): cambia esos bytes conservando el formato (con historial).
    DialogoOrtografia(AreaTexto* vista, Ortografia* orto,
                      std::function<void(int, int, const std::string&)> reemplazar);
    ~DialogoOrtografia();

    void mostrar();

private:
    AreaTexto* vista_;
    Ortografia* orto_;
    std::function<void(int, int, const std::string&)> reemplazar_;
    Fl_Window* ventana_;
    Fl_Output* contexto_;
    Fl_Input* cambio_;
    Fl_Hold_Browser* lista_;
    Fl_Button* botones_[5];
    std::vector<std::string> sugerencias_;

    int inicio_ = 0;          // donde empezo la revision
    bool vuelta_ = false;     // ya se llego al final y se sigue desde el principio
    int pos_ = 0;             // desde donde buscar el proximo error
    int ini_ = -1, fin_ = -1; // el error que se muestra
    std::string palabra_;
    int errores_ = 0;         // cuantos se mostraron

    void buscarSiguiente();
    void mostrarError();
    void terminar(bool avisar);
    bool sigueAhi() const;    // el error mostrado no se edito a mano
    void desplazarInicio(int pos, int diferencia);

    enum Accion { CAMBIAR, CAMBIAR_TODAS, OMITIR, OMITIR_TODAS, AGREGAR };
    void hacer(Accion a);
    static void cb_boton(Fl_Widget* w, void* v);
    static void cb_lista(Fl_Widget* w, void* v);
    static void cb_cerrar(Fl_Widget* w, void* v);
};

#endif
