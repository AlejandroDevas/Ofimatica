#ifndef BUSCAR_H
#define BUSCAR_H

#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Text_Editor.H>
#include <FL/Fl_Window.H>

// Ventana de Buscar / Reemplazar (no modal: se puede seguir escribiendo).
class DialogoBuscar {
public:
    explicit DialogoBuscar(Fl_Text_Editor* editor);
    ~DialogoBuscar();

    void mostrar(bool conReemplazo);
    bool siguiente(bool haciaAtras = false);   // false si no lo encontro (avisa)
    bool hayBusqueda() const;

private:
    Fl_Text_Editor* editor_;
    Fl_Window* ventana_;
    Fl_Input* buscar_;
    Fl_Input* reemplazar_;
    Fl_Check_Button* mayusculas_;
    Fl_Button* bReemplazar_;
    Fl_Button* bTodo_;

    static void cb_siguiente(Fl_Widget*, void*);
    static void cb_anterior(Fl_Widget*, void*);
    static void cb_reemplazar(Fl_Widget*, void*);
    static void cb_todo(Fl_Widget*, void*);
    static void cb_cerrar(Fl_Widget*, void*);

    void reemplazar();
    void reemplazarTodo();
};

#endif
