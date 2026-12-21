#ifndef CALCULO_H
#define CALCULO_H

#include "utf8.h"
#include <functional>
#include <memory>
#include <vector>
#include <FL/Fl_Box.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Window.H>
#include "gestor_archivo.h"
#include "buscar_calc.h"
#include "libro.h"
#include "vista_tabla.h"

// Barra de formulas: Enter confirma y baja, Tab confirma y avanza, Esc cancela.
class EntradaFormula : public Fl_Input {
public:
    EntradaFormula(int x, int y, int w, int h) : Fl_Input(x, y, w, h) {}
    std::function<void(int, int)> alConfirmar;   // (filas, columnas) a moverse despues de confirmar
    std::function<void()> alCancelar;
    int handle(int e) override;
};

// Modulo de hoja de calculo: ventana, edicion de celdas, portapapeles, deshacer,
// formatos y hojas. Abrir y guardar lo resuelve GestorArchivo (ODS nativo, CSV).
class Calculo {
public:
    Calculo(int w, int h, const char* titulo);
    ~Calculo();
    void mostrar();
    Fl_Window* ventana() { return window_; }
    bool abrir(const std::string& ruta) { return gestor_->abrirRuta(ruta); }
    bool ofrecerRecuperacion() { return gestor_->ofrecerRecuperacion(); }

    // Para la linea de comandos (--pdf) y las pruebas: cargar sin ventana.
    static bool cargarEn(const std::string& ruta, Libro& libro, std::string& error);

private:
    // Un paso de deshacer: el rango antes y despues del cambio.
    struct Cambio {
        int hoja, f1, c1, f2, c2;
        std::vector<Libro::CeldaGuardada> antes, despues;
        // cambios que mueven todo (insertar o eliminar filas, hojas): el libro entero.
        // "todoDespues" se toma recien al deshacer (el libro en ese momento es
        // justo el de despues del cambio), asi la pila de deshacer guarda una sola
        // copia por paso y no dos.
        std::shared_ptr<Libro::Instantanea> todoAntes, todoDespues;
        size_t bytes = 0;   // memoria aproximada del paso (para el tope)
    };
    // Lo ultimo que se copio desde esta ventana: si el portapapeles trae el mismo
    // texto, se pegan las formulas y formatos y no solo lo que se veia.
    struct Copiado {
        std::string tsv;
        int hoja = -1, f1 = 0, c1 = 0, f2 = 0, c2 = 0;
        std::vector<Libro::CeldaGuardada> celdas;
    };

    Fl_Window* window_;
    // Como estaba escrito el .csv abierto, para guardarlo igual. Uno nuevo va en
    // UTF-8 con BOM: asi Excel lo abre con las tildes bien.
    utf8::Codificacion codificacionCsv_ = utf8::UTF8_BOM;
    bool crlfCsv_ = false;
    Fl_Menu_Bar* menu_;
    Fl_Box* etiquetaCelda_;
    EntradaFormula* entrada_;
    VistaTabla* tabla_;
    Fl_Group* pestanas_;
    Fl_Box* estado_;
    Libro libro_;
    std::unique_ptr<GestorArchivo> gestor_;
    bool editando_ = false;   // hay texto escrito en la barra que todavia no se confirmo
    std::vector<Cambio> deshacer_, rehacer_;
    Copiado copiado_;
    std::string textoEstado_;
    std::string aviso_;   // mensaje pasajero en la barra de estado (hasta moverse de celda)
    std::unique_ptr<DialogoBuscarCalc> buscar_;

    static void cb_cambio(Fl_Widget*, void* v);
    static void cb_pestana(Fl_Widget* w, void* v);

    int hoja() const { return tabla_->hoja(); }
    void construirMenu();
    void irA(int fila, int col, bool extender = false);
    void confirmarEdicion();
    void cancelarEdicion();
    void empezarEdicion(bool conservarTexto);
    void actualizarBarra();
    void actualizarEstado();
    void reconstruirPestanas();
    void cambiarHoja(int h);
    void documentoNuevo();    // tras abrir o vaciar

    // Hace fn() registrando el rango para poder deshacerlo.
    void cambiar(int f1, int c1, int f2, int c2, const std::function<void()>& fn);
    // Hace fn() guardando el libro entero para poder deshacerlo (fn devuelve false
    // si no cambio nada). "h" es la hoja que se muestra al deshacer.
    bool cambiarTodo(int h, const std::function<bool()>& fn);
    void apilar(Cambio c);   // a la pila de deshacer, respetando el tope de memoria
    void deshacer();
    void rehacer();
    void aplicar(Cambio& c, bool haciaAtras);

    void borrarSeleccion();
    void copiar(bool cortar);
    void pegar(const char* texto);
    void rellenar(int hastaF, int hastaC);
    void rellenarHacia(bool abajo);
    void dialogoFormato();
    void rangoAFormatear(int& f1, int& c1, int& f2, int& c2);   // el rango elegido, recortado si es enorme
    void ponerBordes(int tipo);   // 0 todos, 1 contorno, 2 linea abajo, 3 quitar
    void alternarNegrita();
    void ponerTipoFormato(Formato::Tipo t);
    void anchoColumna();
    void combinarCeldas(bool combinar);   // false: separa las combinadas del rango
    void ordenar(bool ascendente);
    void nuevaHoja();
    void renombrarHoja();
    void eliminarHoja();
    void menuContextual(int x, int y);
    void imprimir();
    void exportarPdf();
    void graficar();
    // Inserta o elimina las filas (o columnas) del rango elegido.
    void estructura(bool filas, bool insertar);
    void abrirBuscar(bool conReemplazo);
    bool buscarSiguiente(bool atras);   // false si no hay nada (avisa)
    void reemplazarActual();
    void reemplazarTodo();
};

#endif
