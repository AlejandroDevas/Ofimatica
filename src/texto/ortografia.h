#ifndef ORTOGRAFIA_H
#define ORTOGRAFIA_H

#include <string>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Display.H>

// Corrector ortografico opcional. Carga libhunspell con dlopen solo cuando el
// usuario lo activa: si no esta instalada, el programa funciona igual y avisa
// como instalarla. Las palabras mal escritas se marcan en el buffer de estilos
// (subrayado rojo punteado); la revision va por partes para no trabar la ventana.
class Ortografia {
public:
    Ortografia(Fl_Text_Display* vista, Fl_Text_Buffer* estilos);
    ~Ortografia();

    bool activar();          // false si no hay biblioteca o diccionario (ver error())
    void desactivar();       // quita las marcas
    bool activa() const { return manejador_ != nullptr; }
    const std::string& error() const { return error_; }

    void revisarTodo();
    void cambio(int pos, int nInsertados);   // revisar de nuevo la zona editada

private:
    Fl_Text_Display* vista_;
    Fl_Text_Buffer* estilos_;
    void* biblioteca_ = nullptr;
    void* manejador_ = nullptr;
    void* (*crear_)(const char*, const char*) = nullptr;
    int (*revisar_)(void*, const char*) = nullptr;
    void (*destruir_)(void*) = nullptr;
    std::string error_;
    int pendienteIni_ = -1, pendienteFin_ = -1;   // zona que falta revisar

    static void cb_trabajar(void* v);
    void pendiente(int ini, int fin);
    void revisarRango(int ini, int fin);
    void marcar(int ini, int fin, bool error);
};

#endif
