#ifndef EDITOR_H
#define EDITOR_H

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <FL/Fl_Box.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Menu_Bar.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Toggle_Button.H>
#include <FL/Fl_Double_Window.H>
#include "area_texto.h"
#include "buscar.h"
#include "doc_texto.h"
#include "utf8.h"
#include "gestor_archivo.h"

class Ortografia;

// Modulo de texto. Se ocupa de la ventana, los menus, la barra de formato y el
// area de texto; abrir, guardar, recientes y autoguardado los resuelve GestorArchivo.
//
// El formato vive en un segundo buffer (estilos_) con un byte de estilo por cada
// byte de texto (ver doc_texto.h); AreaTexto lo usa para dibujar.
class Editor {
public:
    Editor(int w, int h, const char* titulo);
    ~Editor();
    void mostrar(int argc, char** argv);
    Fl_Window* ventana() { return window_; }
    bool abrir(const std::string& ruta) { return gestor_->abrirRuta(ruta); }
    bool ofrecerRecuperacion() { return gestor_->ofrecerRecuperacion(); }

    DocTexto documento() const;
    void ponerDocumento(const DocTexto& d);

    void deshacer();
    void rehacer();

private:
    Fl_Window* window_;
    Fl_Menu_Bar* menu_;
    Fl_Group* barra_;
    Fl_Toggle_Button* bNegrita_;
    Fl_Toggle_Button* bCursiva_;
    Fl_Toggle_Button* bSubrayado_;
    Fl_Toggle_Button* bAlinear_[4];
    Fl_Choice* tipoParrafo_;
    Fl_Choice* interlineado_;
    AreaTexto* textEditor_;
    Fl_Text_Buffer* buffer_;
    Fl_Text_Buffer* estilos_;
    Fl_Box* estado_;
    std::unique_ptr<GestorArchivo> gestor_;
    std::unique_ptr<DialogoBuscar> buscar_;
    std::unique_ptr<Ortografia> ortografia_;
    std::unique_ptr<class DialogoOrtografia> revisor_;
    EstiloVista tabla_[estilo::CANT_ESTILOS];

    bool cargando_;          // true mientras cambiamos el buffer por codigo (no cuenta como edicion)
    bool sinFormato_;        // lo que se inserta ahora va sin negrita/cursiva (viñetas)
    int bitsPendientes_;     // formato de lo proximo que se escriba
    int ultimaPos_ = -1;     // donde estaba el cursor la ultima vez
    int tipoLineaFinal_ = 0; // tipo elegido para la ultima linea cuando todavia esta vacia
    int formatoFinal_ = 0;    // formato de parrafo de la ultima linea (no tiene salto donde guardarlo)
    bool contarPalabras_;
    int palabras_;
    int fuente_, tamano_;
    std::string textoEstado_;
    // Como estaba escrito el .txt abierto, para guardarlo igual (un .txt de Windows
    // en Latin-1 con CRLF sigue asi y lo abre bien el Bloc de notas viejo).
    utf8::Codificacion codificacionTxt_ = utf8::UTF8;
    bool crlfTxt_ = false;

    // ---- deshacer y rehacer propios: texto y formato juntos. Fl_Text_Buffer solo
    // guarda el texto, asi que deshacer una negrita borraba lo escrito antes.
    // Un paso es un reemplazo en "pos" (texto con su formato) o un cambio de
    // formato solo. Todo lo que cambia en un mismo evento (reemplazar todo, poner
    // viñetas, pegar sobre una seleccion) forma un grupo, que se deshace de una
    // vez; lo que se escribe seguido se junta por palabras.
    struct Paso {
        bool soloEstilo;
        int pos;
        std::string borrado, borradoEst;       // lo que habia en pos
        std::string insertado, insertadoEst;   // lo que quedo
    };
    struct Grupo { std::vector<Paso> pasos; size_t bytes = 0; };
    std::vector<Grupo> deshacer_, rehacer_;
    size_t bytesHistorial_ = 0;
    bool grupoAbierto_ = false;
    bool aplicandoHistorial_ = false;
    const std::string* estilosPendientes_ = nullptr;   // formato de lo que inserta deshacer/rehacer

    void registrar(Paso p);
    void cambiarEstilos(int ini, int fin, const std::string& nuevo);   // estilos_ con historial
    static void cb_cerrarGrupo(void* v);
    void cerrarGrupo();
    void aplicarGrupo(const Grupo& g, bool atras);
    void vaciarHistorial();

    // Listas numeradas: tras un cambio que pueda tocar la numeracion (saltos de
    // linea, el principio de un parrafo) se renumeran las listas de esa zona al
    // cerrar el grupo, asi la renumeracion se deshace junto con el cambio.
    bool renumerarPendiente_ = false;
    bool renumerando_ = false;
    int renumerarIni_ = 0, renumerarFin_ = 0;
    void pedirRenumerar(int ini, int fin);
    void renumerar();
    size_t prefijoEn(int linea, int* numero) const;   // estilo::prefijoLista sobre el buffer
    bool enterEnLista();
    bool numerosPagina_ = true;

    static void cb_modificado(int pos, int nInserted, int nDeleted,
                              int nRestyled, const char* deleted, void* v);
    static void cb_estado(void* v);

    void crearMenus();
    void crearBarra(int w);
    void aplicarFuente();
    void cambiarTamano(int delta);   // 0 = volver al tamano normal
    void programarEstado();
    void actualizarEstado();
    void cursorMovido();
    void irALinea();

    // Formato
    void alternarBits(int bit);
    void ponerTipoParrafo(int tipo);
    void alternarLista(bool numerada);
    // Formato de parrafo (alineacion, interlineado, sangria): va en el salto de linea.
    void ponerAlineacion(int a);           // a la seleccion; si ya la tenian, vuelve a la izquierda
    void ponerInterlineado(int i);
    void cambiarSangria(int paso);         // +1 aumentar, -1 reducir, 0 primera linea, -2 quitar
    void ponerFormatoFinal(int f);         // con historial
    int formatoDeLinea(int pos) const;
    int alineacionDeLinea(int pos) const;
    std::vector<int> finalesSeleccion() const;   // fin de cada linea tocada por la seleccion
    void cambiarFormato(const std::vector<int>& finales, const std::function<int(int)>& nuevo);
    void rangoDeLineas(int& ini, int& fin) const;   // lineas tocadas por la seleccion o el cursor
    // El parrafo toma el tipo de su primer caracter; formato >= 0: el que debe quedar
    // (al unir dos parrafos se queda el del primero).
    void normalizarLinea(int pos, int formato = -1);
    int tipoDeLinea(int pos, int excluirIni, int excluirFin) const;

    // Tablas (ver estilo::CELDA). Cada operacion pasa en un solo evento: se deshace
    // de una vez.
    // del menu Tabla, las que solo valen dentro de una tabla (por ruta: los indices
    // cambian cuando se actualizan los recientes)
    std::vector<const char*> itemsTabla_;
    int menuTablaActivo_ = -1;   // -1: sin actualizar todavia
    bool enterEnTabla();            // Enter: fila nueva abajo; en una fila vacia, sale de la tabla
    void dialogoInsertarTabla();
    void insertarTabla(const std::string& filas);   // en el cursor, como bloque aparte
    void insertarFila(bool abajo);
    void insertarColumna(bool derecha);
    void eliminarFila();
    void eliminarColumna();
    void eliminarTabla();
    bool tablaEn(int pos, int& primera, int& fin) const;   // inicio de la primera fila y fin de la ultima
    std::vector<int> filasDe(int primera, int fin) const;  // inicio de cada fila
    int columnaEn(int pos) const;
    int inicioCelda(int fila, int columna) const;   // o el fin de la fila si tiene menos celdas
    int finCelda(int inicio) const;
    int celdasDeFila(int fila) const;

    void menuContextual(int x, int y);   // clic derecho
    void reemplazarPalabra(int ini, int fin, const std::string& nuevo);

    void imprimir();
    void exportarPdf();
};

#endif
