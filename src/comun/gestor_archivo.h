#ifndef GESTOR_ARCHIVO_H
#define GESTOR_ARCHIVO_H

#include <functional>
#include <string>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Window.H>
#include "documento.h"

// Todo lo que tiene que ver con "el archivo" de una ventana, comun a todos los
// modulos (texto, calculo...): ruta actual, aviso de cambios sin guardar,
// Nuevo / Abrir / Guardar / Guardar como / Salir, y el titulo de la ventana.
//
// Cada modulo solo le dice como sacar su contenido como texto y como cargarlo.
class GestorArchivo {
public:
    using ObtenerTexto = std::function<std::string()>;
    using PonerTexto   = std::function<void(const std::string&)>;

    // filtro: patron del selector de archivos, por ejemplo "*" o "*.csv".
    GestorArchivo(Fl_Window* ventana, const std::string& tituloBase,
                  const std::string& filtro, ObtenerTexto obtener, PonerTexto poner);

    // Agrega Archivo/Nuevo, Abrir, Guardar, Guardar como y Salir con sus atajos.
    void agregarMenuArchivo(Fl_Menu_Bar* menu);

    // El modulo debe llamar a esto cuando el usuario edita algo.
    void marcarModificado();

    void nuevo();
    void abrir();
    bool abrirRuta(const std::string& ruta);   // sin preguntar ni mostrar selector
    bool guardar();
    bool guardarComo();
    void salir();

    bool modificado() const { return documento_.modificado(); }
    const std::string& ruta() const { return rutaActual_; }

private:
    Fl_Window* ventana_;
    std::string tituloBase_;
    std::string tituloVentana_;  // FLTK guarda el puntero: debe vivir mientras exista la ventana
    std::string filtro_;
    ObtenerTexto obtener_;
    PonerTexto poner_;
    Documento documento_;
    std::string rutaActual_;

    static void cb_nuevo(Fl_Widget*, void*);
    static void cb_abrir(Fl_Widget*, void*);
    static void cb_guardar(Fl_Widget*, void*);
    static void cb_guardarComo(Fl_Widget*, void*);
    static void cb_salir(Fl_Widget*, void*);

    bool escribirEn(const std::string& ruta);
    bool confirmarDescartar();   // false si el usuario cancela
    void actualizarTitulo();
};

#endif
