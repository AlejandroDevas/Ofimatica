#ifndef AREA_TEXTO_H
#define AREA_TEXTO_H

#include <FL/Fl_Group.H>
#include <FL/Fl_Scrollbar.H>
#include <FL/Fl_Text_Buffer.H>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

// Como se dibuja cada codigo de estilo (ver doc_texto.h).
struct EstiloVista {
    Fl_Font fuente = FL_HELVETICA;
    int tamano = 14;
    Fl_Color color = FL_BLACK;
    bool subrayado = false;
    bool ortografia = false;   // subrayado rojo de palabra desconocida
};

// Area de texto propia, por parrafos. Reemplaza a Fl_Text_Editor, que dibuja todas
// las lineas desde el borde izquierdo y con el mismo alto: aqui cada parrafo tiene
// su alineacion (izquierda, centro, derecha, justificado), los titulos su tamano
// real y las listas sangria colgante. El texto se ve en una columna del ancho de
// la hoja impresa (como en la vista de pagina de otros procesadores de texto).
//
// El modelo sigue siendo el de antes: dos Fl_Text_Buffer (texto y un byte de estilo
// por byte de texto) que son del Editor. Asi deshacer, buscar, la ortografia y las
// listas no cambian. El area escucha los cambios del texto; cuando el Editor cambia
// solo estilos, avisa con redisplay_range().
//
// Para que abrir un documento largo no tarde en un equipo viejo, los parrafos se
// maquetan cuando se ven (y el resto de a poco, en segundo plano). Mientras tanto
// su alto es una estimacion; el desplazamiento se guarda como "parrafo de arriba +
// pixeles", asi lo que se ve no salta cuando la estimacion se corrige.
//
// Tablas (ver estilo::CELDA): una fila se maqueta como celdas del mismo ancho, una
// al lado de la otra, cada una con sus lineas. El area cuida que no se borre un
// separador de celdas ni se una una fila con otro parrafo; Tab pasa a la celda
// siguiente.
class AreaTexto : public Fl_Group {
public:
    AreaTexto(int x, int y, int w, int h);
    ~AreaTexto() override;

    void buffer(Fl_Text_Buffer* texto, Fl_Text_Buffer* estilos);
    Fl_Text_Buffer* buffer() const { return texto_; }
    // tabla: una entrada por codigo de estilo; tamanoBase: el de la letra normal (zoom)
    void estilos(const EstiloVista* tabla, int cantidad, int tamanoBase);
    // Tipo y formato (estilo::formatoCon) del ultimo parrafo, que no tiene salto de
    // linea donde guardarlos.
    void ponerFinal(int tipo, int formato);

    int insert_position() const { return cursor_; }
    void insert_position(int p);
    void show_insert_position();
    void insert(const char* t);           // en el cursor, en lugar de la seleccion
    // Borra la seleccion sin romper tablas: de las filas que no se borran enteras
    // quedan los separadores de celdas (las celdas quedan vacias).
    void borrarSeleccion();
    bool enFila(int pos) const;           // ¿pos esta en una fila de tabla?
    // Celda que contiene pos: [ini, fin) sin separadores. false si no es una fila.
    bool celdaEn(int pos, int& ini, int& fin) const;
    void redisplay_range(int ini, int fin);

    void cortar();
    void copiar();
    void pegar();
    void seleccionarTodo();

    std::function<void()> alMoverCursor;
    std::function<void(int)> alZoom;     // +1 / -1 (Ctrl + rueda)
    std::function<bool()> alEnter;       // true si el Editor ya resolvio el Enter
    // Tab en la ultima celda de la tabla (el Editor agrega una fila)
    std::function<void()> alTabFinal;
    // Pegar una tabla (filas como las de estilo::tablaVacia) fuera de una tabla
    std::function<void(const std::string&)> alPegarTabla;
    // Clic derecho (o tecla Menu, o Shift+F10): mostrar el menu en (x, y). El cursor
    // ya esta donde se hizo clic, salvo que fuera dentro de la seleccion.
    std::function<void(int, int)> alMenu;

    int handle(int e) override;
    void draw() override;
    void resize(int x, int y, int w, int h) override;

private:
    // Una pieza es una palabra con sus espacios, un tabulador o un cambio de estilo.
    struct Pieza { int ini, fin; int x, ancho; char estilo; };
    // x de las piezas ya con la alineacion y la sangria; xIni: donde va el cursor en una
    // linea vacia; abajo: lo que agrega el interlineado debajo del texto (va en alto);
    // celda: la de la fila (-1 si no es fila); ultima: ultima linea del parrafo o de la celda
    struct Linea { int ini, fin; int y, alto, base; int pieza0, piezas; int xIni; int abajo = 0; int celda = -1; bool ultima = true; };
    struct Parrafo {
        int inicio = 0;
        bool listo = false;   // maquetado (si no, alto es una estimacion)
        int alto = 0;         // sin el espacio de antes
        int antes = 0;        // espacio antes del parrafo (no cuenta en el primero)
        std::vector<Linea> lineas;
        std::vector<Pieza> piezas;
        std::vector<int> bordes;   // fila de tabla: x de los bordes de las celdas (vacio si no es fila)
    };
    struct Metrica { int alto, descenso; };

    Fl_Scrollbar* barra_;
    Fl_Text_Buffer* texto_ = nullptr;
    Fl_Text_Buffer* estilosBuf_ = nullptr;
    std::vector<EstiloVista> tabla_;
    std::vector<Metrica> metricas_;
    std::vector<std::unordered_map<std::string, int>> anchos_;   // cache por estilo
    int tamanoBase_ = 14;
    int anchoTab_ = 64;
    double anchoByte_ = 7;   // para estimar el alto de lo que no se maqueto
    int tipoFinal_ = 0, formatoFinal_ = 0;

    std::vector<Parrafo> pars_;
    int largo_ = 0;                 // largo del texto segun pars_
    std::vector<int> ys_;           // y de cada parrafo (con estimaciones)
    bool ysSucio_ = true;
    int anchoCol_ = 0;              // ancho con que se maqueto
    int pendIni_ = -1, pendFin_ = -1;   // estilos cambiados antes de actualizar pars_

    int primero_ = 0, despl_ = 0;   // parrafo de arriba y cuanto de el queda oculto
    int cursor_ = 0, ancla_ = 0;
    int xPreferida_ = -1;           // para subir y bajar en linea recta
    int modoArrastre_ = 0;          // 0 letras, 1 palabras, 2 parrafos
    int arrastreIni_ = 0, arrastreFin_ = 0;
    bool arrastrando_ = false;
    int ratonX_ = 0, ratonY_ = 0;   // ultima posicion al arrastrar (para el autodesplazamiento)
    int fondoSig_ = 0;              // por donde va el maquetado en segundo plano

    static void cb_texto(int pos, int nIns, int nDel, int nRestyled, const char* borrado, void* v);
    static void cb_barra(Fl_Widget* w, void* v);
    static void cb_fondo(void* v);
    static void cb_autodesplazar(void* v);
    void cambioTexto(int pos, int nIns, int nDel, const char* borrado);
    void reconstruir();
    void invalidar(int ini, int fin);
    void invalidarTodo();

    // geometria
    int anchoUtil() const;
    int anchoColumna() const;
    int xColumna() const;
    int altoBloque(int k);   // espacio de antes + alto
    int espacioAntes(int tipo, bool lista) const;
    int relleno() const;     // margen blanco a los lados de la columna
    void calcularYs();
    int indiceDe(int pos) const;   // parrafo que contiene pos
    int finDe(int k) const;        // fin del parrafo k (sin el salto)
    int tipoDe(int k) const;
    int formatoDe(int k) const;
    int anchoSangria() const;   // 1,25 cm en pantalla
    std::string textoDe(int k) const;
    std::string estilosDe(int k) const;
    int medir(char estilo, const char* s, int n);
    void maquetar(int k);
    int cortarLineas(const std::string& t, const std::string& s, int i0, int i1, int ancho, int xIzq,
                     int primera, int sangria, int alin, double factor, int tipo, int celda, int y0,
                     std::vector<Pieza>& P, std::vector<Linea>& lineas);
    bool esFilaK(int k) const;     // sin maquetar
    int margenCelda() const;
    int celdaEnX(const Parrafo& p, int x) const;
    int lineaDeCelda(const Parrafo& p, int celda, bool ultima) const;
    int lineaPorX(int k, int x, bool ultima);   // primera o ultima linea (de la celda bajo x)
    int estimar(int k) const;

    // desplazamiento
    void normalizarDesplazamiento();
    void desplazar(int dy);
    void actualizarBarra();

    // cursor
    struct Lugar { int k, l; };   // parrafo y linea
    Lugar lugarDe(int pos);
    int xDe(int pos, Lugar lg);
    int posEnLinea(Lugar lg, int x);
    bool posDeXY(int mx, int my, int& pos);
    bool yDeLinea(Lugar lg, int& y);   // y en pantalla, si se ve
    void moverCursor(int pos, bool extender);
    void subirBajar(int lineas);
    void paginar(int dir);

    // edicion
    void insertarTexto(const char* t, int n);
    void pegarTexto(const char* t, int n);
    void borrarHacia(int dir, bool palabra);
    void borrarRango(int a, int b);
    bool unirPermitido(int salto, int& quitarIni, int& quitarFin);
    void irACelda(int dir);
    int inicioPalabra(int pos) const;
    int finPalabra(int pos) const;
    int manejarTecla();
    int manejarRaton(int e);
    void seleccionarArrastre(int pos);
};

#endif
