#ifndef GESTOR_ARCHIVO_H
#define GESTOR_ARCHIVO_H

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <thread>
#include <string>
#include <vector>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Window.H>

// Un formato de archivo que entiende un modulo. El modulo hace la lectura y la
// escritura; GestorArchivo decide cual usar segun la extension.
struct FormatoArchivo {
    using Funcion = std::function<bool(const std::string& ruta, std::string& error)>;
    std::string descripcion;   // "Documento ODF"
    std::string ext;           // "odt" (sin punto, en minusculas)
    Funcion cargar;            // vacio: no se puede abrir
    Funcion guardar;           // vacio: solo se importa
    bool conPerdida = false;   // guardar asi pierde informacion (formato, varias hojas...)
};

// Todo lo que tiene que ver con "el archivo" de una ventana, comun a todos los
// modulos: ruta actual, aviso de cambios sin guardar, Nuevo / Abrir / Recientes /
// Guardar / Guardar como / Salir, el titulo de la ventana y el autoguardado.
//
// El primer formato de la lista es el nativo: es el que se propone al guardar
// un documento nuevo y el que usa el autoguardado.
class GestorArchivo {
public:
    // idModulo: "texto", "calc"... (nombre de los archivos de recuperacion)
    // limpiar: dejar el modulo con un documento vacio.
    GestorArchivo(Fl_Window* ventana, const std::string& tituloBase, const std::string& idModulo,
                  std::vector<FormatoArchivo> formatos, std::function<void()> limpiar);
    ~GestorArchivo();

    // Agrega Archivo/Nuevo, Abrir, Recientes, Guardar y Guardar como.
    // El modulo puede agregar sus propias entradas (Imprimir...) y luego llama a agregarSalir().
    void agregarMenuArchivo(Fl_Menu_Bar* menu);
    void agregarSalir(Fl_Menu_Bar* menu);

    // Se llama antes de un guardado pedido por el usuario (no antes del autoguardado):
    // por ejemplo, para confirmar una celda a medio escribir.
    void antesDeGuardar(std::function<void()> f) { antesDeGuardar_ = std::move(f); }

    // El modulo debe llamar a esto cuando el usuario edita algo.
    void marcarModificado();

    // Si quedo un autoguardado de una sesion que termino mal, ofrece recuperarlo.
    // Devuelve true si se recupero un documento.
    bool ofrecerRecuperacion();

    void nuevo();
    void abrir();
    bool abrirRuta(const std::string& ruta);
    static const long long MAX_ARCHIVO = 256LL << 20;   // mas que esto no se abre en un equipo con 2 GB   // sin preguntar ni mostrar selector
    bool guardar();
    bool guardarComo();
    void salir();

    bool modificado() const { return modificado_; }
    const std::string& ruta() const { return rutaActual_; }

private:
    bool cargarSeguro(int formato, const std::string& ruta, std::string& error);
    struct Reciente { GestorArchivo* gestor; std::string ruta; };

    Fl_Window* ventana_;
    Fl_Menu_Bar* menu_ = nullptr;
    std::string tituloBase_;
    std::string tituloVentana_;  // FLTK guarda el puntero: debe vivir mientras exista la ventana
    std::string idModulo_;
    std::vector<FormatoArchivo> formatos_;
    std::function<void()> limpiar_;
    std::function<void()> antesDeGuardar_;
    std::string rutaActual_;
    int formatoActual_ = 0;
    bool modificado_ = false;
    bool cambiosSinAutoguardar_ = false;
    // Autoguardado: espera a que el usuario deje de escribir, arma el documento en
    // este hilo (toca el modelo) y lo comprime y escribe en otro (segundo nucleo).
    std::chrono::steady_clock::time_point ultimaEdicion_;
    std::thread hiloAutoguardado_;
    std::atomic<bool> autoguardadoFallo_{false};
    void esperarAutoguardado();   // espera al hilo; si fallo, queda pendiente otra vez
    std::vector<std::unique_ptr<Reciente>> recientes_;

    static void cb_nuevo(Fl_Widget*, void*);
    static void cb_abrir(Fl_Widget*, void*);
    static void cb_guardar(Fl_Widget*, void*);
    static void cb_guardarComo(Fl_Widget*, void*);
    static void cb_salir(Fl_Widget*, void*);
    static void cb_reciente(Fl_Widget*, void*);
    static void cb_autoguardar(void*);

    int formatoPorExtension(const std::string& ruta, bool paraGuardar) const;
    std::string filtro(bool paraGuardar) const;
    bool escribirEn(const std::string& ruta, int formato);
    bool confirmarDescartar();   // false si el usuario cancela
    void actualizarTitulo();
    void actualizarRecientes();
    void dejarLimpio();

    std::string rutaRecuperacion() const;   // archivo de autoguardado de este proceso
    void borrarRecuperacion();
    void programarAutoguardado();
};

#endif
