#ifndef EDITOR_PRESENTA_H
#define EDITOR_PRESENTA_H

#include <functional>
#include <memory>
#include <vector>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Multiline_Input.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Scrollbar.H>
#include <FL/Fl_Widget.H>
#include "dibujo.h"
#include "gestor_archivo.h"
#include "presentacion.h"

// Columna de miniaturas a la izquierda. Cada miniatura se dibuja una vez en una
// imagen y se reutiliza hasta que esa diapositiva cambia.
class Miniaturas : public Fl_Widget {
public:
    Miniaturas(int x, int y, int w, int h, Presentacion* p, Dibujante* d);
    int actual = 0;
    std::function<void(int)> alElegir;
    std::function<void(int, int)> alReordenar;   // arrastrar la miniatura "desde" al lugar "hasta"
    void invalidar(int i);          // -1: todas
    void asegurarVisible(int i);
    void desplazar(int v);
    int handle(int e) override;
    void draw() override;
    Fl_Scrollbar* barra = nullptr;

private:
    Presentacion* p_;
    Dibujante* dib_;
    std::vector<std::unique_ptr<Fl_RGB_Image>> cache_;
    int desplazamiento_ = 0;
    int arrastrada_ = -1, destino_ = -1;   // arrastre de una miniatura: cual y donde caeria
    int altoItem() const;
    int indiceEn(int ey) const;
    void actualizarBarra();
};

// Cuadro de edicion que se pone encima del cuadro de texto que se edita.
class EntradaCaja : public Fl_Multiline_Input {
public:
    EntradaCaja(int x, int y, int w, int h) : Fl_Multiline_Input(x, y, w, h) {}
    std::function<void()> alTerminar;
    int handle(int e) override;
};

class EditorPresenta;

// La diapositiva actual, grande: elegir, mover y redimensionar cuadros.
class VistaDiapo : public Fl_Widget {
public:
    VistaDiapo(int x, int y, int w, int h, EditorPresenta* ed);
    int seleccion = -1;     // indice del cuadro elegido
    int handle(int e) override;
    void draw() override;
    void rectPantalla(const Caja& c, int& x, int& y, int& w, int& h) const;

private:
    EditorPresenta* ed_;
    enum Arrastre { NADA, MOVER, REDIMENSIONAR } arrastre_ = NADA;
    int ox_ = 0, oy_ = 0;       // donde empezo el arrastre (pantalla)
    Caja original_;             // el cuadro antes del arrastre
    bool huboCambio_ = false;
    double escala() const;
    void areaDiapo(int& x, int& y, int& w, int& h) const;
    int cuadroEn(int ex, int ey) const;
    bool sobreAsa(int ex, int ey) const;
};

class EditorPresenta {
public:
    EditorPresenta(int w, int h, const char* titulo);
    ~EditorPresenta();
    void mostrar();
    bool abrir(const std::string& ruta) { return gestor_->abrirRuta(ruta); }
    bool ofrecerRecuperacion() { return gestor_->ofrecerRecuperacion(); }

    // Para --pdf en la linea de comandos.
    // Reduce a 1366 x 768 las imagenes mas grandes (las de un PPTX vienen enteras).
    static void reducirImagenes(Presentacion& p);
    static bool exportarPdfA(const Presentacion& p, const std::string& ruta, std::string& error);

private:
    friend class VistaDiapo;
    Fl_Double_Window* window_;
    Fl_Menu_Bar* menu_;
    Miniaturas* miniaturas_;
    VistaDiapo* vista_;
    EntradaCaja* entrada_;
    Fl_Multiline_Input* notas_;
    bool notasEnCurso_ = false;               // ya se guardo el estado para deshacer lo que se escribe
    Presentacion p_;
    Dibujante dib_;
    std::unique_ptr<GestorArchivo> gestor_;
    int actual_ = 0;
    int editando_ = -1;                       // cuadro cuyo texto se esta editando
    std::vector<std::vector<Diapositiva>> deshacer_, rehacer_;
    std::vector<int> deshacerActual_, rehacerActual_;

    Diapositiva& diapo() { return p_.diapositivas[actual_]; }
    void construirMenu();
    void ir(int i);
    void cambio();                            // la diapositiva actual cambio: redibujar y marcar
    void guardarEstado();                     // antes de cambiar algo (para deshacer)
    void deshacer();
    void rehacer();
    void documentoNuevo();

    void nuevaDiapositiva(Presentacion::Plantilla p);
    void duplicar();
    void eliminarDiapositiva();
    void moverDiapositiva(int delta);
    void moverDiapositivaA(int desde, int hasta);
    void colorDeFondo();
    void colorDeLetra();
    void notasCambiaron();
    void insertarTexto();
    void insertarImagen();
    void eliminarCuadro();
    void editarTexto(int caja);
    void terminarEdicion();
    void tamanoLetra(int delta);
    void alternar(bool Caja::*campo);
    void alternarCentro();
    void presentar(bool desdeElPrincipio);
    void exportarPdf();
};

#endif
