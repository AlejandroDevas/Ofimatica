#include "editor.h"
#include <FL/Fl.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Spinner.H>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
#include "archivo.h"
#include "estilo.h"
#include "config.h"
#include "formatos_texto.h"
#include "impresion.h"
#include "ortografia.h"
#include "dialogo_ortografia.h"

namespace {
const int ALTO_MENU = 25;
const int ALTO_BARRA = 30;
const int ALTO_ESTADO = 20;
const int TAMANO_NORMAL = 14;
const int ARRIBA = ALTO_MENU + ALTO_BARRA;

struct OpcionFuente { const char* nombre; Fl_Font fuente; };
const OpcionFuente FUENTES[] = {
    {"Sans", FL_HELVETICA}, {"Serif", FL_TIMES}, {"Monoespaciada", FL_COURIER},
};

Editor* deMenu(void* v) { return static_cast<Editor*>(v); }
}

// Boton de alineacion: cuatro rayas como en cualquier procesador de textos.
class BotonAlinear : public Fl_Toggle_Button {
public:
    BotonAlinear(int x, int y, int w, int h, int alineacion) : Fl_Toggle_Button(x, y, w, h), alin_(alineacion) {}
    void draw() override {
        Fl_Toggle_Button::draw();
        fl_color(active_r() ? labelcolor() : fl_inactive(labelcolor()));
        static const int largos[] = {14, 9, 14, 10};
        int cx = x() + w() / 2, arriba = y() + h() / 2 - 6;
        for (int i = 0; i < 4; i++) {
            int l = alin_ == estilo::JUSTIFICADO ? 14 : largos[i];
            int x0 = alin_ == estilo::CENTRO ? cx - l / 2 : (alin_ == estilo::DERECHA ? cx + 7 - l : cx - 7);
            fl_rectf(x0, arriba + i * 4, l, 2);
        }
    }
private:
    int alin_;
};

// Botones de sangria: rayas con una flecha que entra (aumentar) o sale (reducir).
class BotonSangria : public Fl_Button {
public:
    BotonSangria(int x, int y, int w, int h, bool aumentar) : Fl_Button(x, y, w, h), aumentar_(aumentar) {}
    void draw() override {
        Fl_Button::draw();
        fl_color(active_r() ? labelcolor() : fl_inactive(labelcolor()));
        int cx = x() + w() / 2, arriba = y() + h() / 2 - 6;
        for (int i = 0; i < 4; i++) {
            bool corta = i == 1 || i == 2;
            fl_rectf(corta ? cx - 1 : cx - 7, arriba + i * 4, corta ? 8 : 14, 2);
        }
        int ax = cx - 7, ay = arriba + 7;   // flecha a la izquierda de las rayas cortas
        if (aumentar_) fl_polygon(ax, ay - 3, ax + 4, ay, ax, ay + 3);
        else fl_polygon(ax + 4, ay - 3, ax, ay, ax + 4, ay + 3);
    }
private:
    bool aumentar_;
};

Editor::Editor(int w, int h, const char* titulo)
    : cargando_(false), sinFormato_(false), bitsPendientes_(0), contarPalabras_(true), palabras_(0) {
    window_ = new Fl_Double_Window(w, h);   // sin parpadeo al redibujar el texto
    menu_ = new Fl_Menu_Bar(0, 0, w, ALTO_MENU);
    crearBarra(w);

    buffer_ = new Fl_Text_Buffer();
    estilos_ = new Fl_Text_Buffer();
    // El historial es nuestro (texto y formato juntos): el de FLTK solo gastaria memoria.
    buffer_->canUndo(0);
    estilos_->canUndo(0);
    buffer_->add_modify_callback(cb_modificado, this);
    textEditor_ = new AreaTexto(0, ARRIBA, w, h - ARRIBA - ALTO_ESTADO);
    textEditor_->buffer(buffer_, estilos_);
    textEditor_->alMoverCursor = [this]() { cursorMovido(); };
    textEditor_->alZoom = [this](int d) { cambiarTamano(d); };
    textEditor_->alEnter = [this]() { return enterEnTabla() || enterEnLista(); };
    textEditor_->alTabFinal = [this]() { insertarFila(true); };
    textEditor_->alPegarTabla = [this](const std::string& filas) { insertarTabla(filas); };
    textEditor_->alMenu = [this](int x, int y) { menuContextual(x, y); };

    estado_ = new Fl_Box(0, h - ALTO_ESTADO, w, ALTO_ESTADO);
    estado_->box(FL_THIN_UP_BOX);
    estado_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    estado_->labelsize(12);

    window_->resizable(textEditor_);
    window_->end();

    // Formatos: el primero (ODT) es el nativo.
    auto errEscritura = "No se pudo escribir (¿disco lleno o sin permiso?).";
    std::vector<FormatoArchivo> formatos;
    formatos.push_back({"Documento ODF", "odt",
        [this](const std::string& ruta, std::string& err) {
            DocTexto d;
            if (!formatos::abrirOdt(ruta, d, err)) return false;
            ponerDocumento(d);
            return true;
        },
        [this](const std::string& ruta, std::string& err) { return formatos::guardarOdt(documento(), ruta, err); }});
    formatos.push_back({"Markdown", "md",
        [this](const std::string& ruta, std::string& err) {
            std::string datos;
            if (!archivo::leer(ruta, datos)) { err = "No se pudo leer el archivo."; return false; }
            ponerDocumento(formatos::deMarkdown(utf8::deArchivo(datos)));
            return true;
        },
        [this, errEscritura](const std::string& ruta, std::string& err) {
            if (archivo::escribir(ruta, formatos::aMarkdown(documento()))) return true;
            err = errEscritura;
            return false;
        }});
    formatos.push_back({"Documento de Word (solo abrir)", "docx",
        [this](const std::string& ruta, std::string& err) {
            DocTexto d;
            if (!formatos::abrirDocx(ruta, d, err)) return false;
            ponerDocumento(d);
            return true;
        }, nullptr});
    FormatoArchivo txt{"Texto plano", "txt",
        [this](const std::string& ruta, std::string& err) {
            std::string datos;
            if (!archivo::leer(ruta, datos)) { err = "No se pudo leer el archivo."; return false; }
            utf8::Codificacion cod;
            std::string texto = utf8::deArchivo(datos, cod);
            bool crlf = utf8::aSaltosUnix(texto);
            DocTexto d;
            d.ponerTextoPlano(texto);
            ponerDocumento(d);
            codificacionTxt_ = cod;   // despues de ponerDocumento, que vuelve a lo de siempre
            crlfTxt_ = crlf;
            return true;
        },
        [this, errEscritura](const std::string& ruta, std::string& err) {
            // las celdas de las tablas, separadas por tabuladores (como al copiar)
            std::string t = estilo::celdasComoTab(documento().texto);
            if (crlfTxt_) t = utf8::aSaltosWindows(t);
            bool perdido;
            std::string bytes = utf8::aArchivo(t, codificacionTxt_, perdido);
            if (perdido) {   // algo no entra en Latin-1 (€ si, pero no ő ni emoji): mejor UTF-8 que perderlo
                codificacionTxt_ = utf8::UTF8_BOM;
                bytes = utf8::aArchivo(t, codificacionTxt_, perdido);
            }
            if (archivo::escribir(ruta, bytes)) return true;
            err = errEscritura;
            return false;
        }, true};
    formatos.push_back(txt);
    // Cualquier otra extension de texto se abre y guarda igual que .txt.
    for (const char* ext : {"csv", "log", "ini", "conf", "c", "cpp", "h", "py", "sh", "html", "xml", "json"}) {
        FormatoArchivo f = txt;
        f.descripcion = std::string("Texto .") + ext;
        f.ext = ext;
        formatos.push_back(f);
    }
    gestor_.reset(new GestorArchivo(window_, titulo, "texto", formatos, [this]() { ponerDocumento(DocTexto()); }));

    buscar_.reset(new DialogoBuscar(textEditor_));
    ortografia_.reset(new Ortografia(textEditor_, estilos_));
    revisor_.reset(new DialogoOrtografia(textEditor_, ortografia_.get(),
                                         [this](int ini, int fin, const std::string& s) { reemplazarPalabra(ini, fin, s); }));
    crearMenus();

    Config& c = Config::global();
    fuente_ = c.entero("texto.fuente", 0);
    if (fuente_ < 0 || fuente_ > 2) fuente_ = 0;
    tamano_ = c.entero("texto.tamano", TAMANO_NORMAL);
    aplicarFuente();
    actualizarEstado();
}

Editor::~Editor() {
    Fl::remove_timeout(cb_estado, this);
    Fl::remove_timeout(cb_cerrarGrupo, this);
    buffer_->remove_modify_callback(cb_modificado, this);
    revisor_.reset();
    ortografia_.reset();
    buscar_.reset();
    delete window_;   // destruye menu_ y textEditor_ (el area se desengancha del buffer)
    delete buffer_;   // los buffers son nuestros: AreaTexto no los libera
    delete estilos_;
}

void Editor::mostrar(int argc, char** argv) {
    (void)argc; (void)argv;   // los argumentos son archivos, no opciones de FLTK
    estilo_visual::ajustarVentana(window_);
    window_->show();
    textEditor_->take_focus();
}

// ---- barra de formato --------------------------------------------------------

void Editor::crearBarra(int w) {
    barra_ = new Fl_Group(0, ALTO_MENU, w, ALTO_BARRA);
    // Los botones con argument() (el bit, la alineacion...) encuentran al Editor en
    // la barra: en FLTK argument() y user_data() son el mismo dato, asi que
    // callback(f, this) borraria el argumento.
    barra_->user_data(this);
    barra_->box(FL_FLAT_BOX);
    int x = 4, y = ALTO_MENU + 3, h = ALTO_BARRA - 6;
    tipoParrafo_ = new Fl_Choice(x, y, 110, h);
    tipoParrafo_->add("Normal|Título 1|Título 2|Título 3");
    tipoParrafo_->value(0);
    tipoParrafo_->tooltip("Tipo de párrafo (Alt+0 normal, Alt+1 a Alt+3 títulos)");
    tipoParrafo_->callback([](Fl_Widget* wd, void* v) {
        deMenu(v)->ponerTipoParrafo(static_cast<Fl_Choice*>(wd)->value());
        deMenu(v)->textEditor_->take_focus();
    }, this);
    tipoParrafo_->clear_visible_focus();
    x += 116;

    auto boton = [&](Fl_Toggle_Button*& b, const char* etiqueta, Fl_Font f, const char* ayuda, int bit) {
        b = new Fl_Toggle_Button(x, y, h + 4, h, etiqueta);
        b->labelfont(f);
        b->tooltip(ayuda);
        b->clear_visible_focus();
        b->callback([](Fl_Widget* wd, void*) {
            Editor* e = deMenu(wd->parent()->user_data());
            e->alternarBits(static_cast<int>(wd->argument()));
            e->textEditor_->take_focus();
        });
        b->argument(bit);
        x += h + 6;
    };
    boton(bNegrita_, "N", FL_HELVETICA_BOLD, "Negrita (Ctrl+B)", estilo::NEGRITA);
    boton(bCursiva_, "C", FL_HELVETICA_ITALIC, "Cursiva (Ctrl+I)", estilo::CURSIVA);
    boton(bSubrayado_, "S", FL_HELVETICA, "Subrayado (Ctrl+U)", estilo::SUBRAYADO);
    x += 6;
    Fl_Button* lista = new Fl_Button(x, y, 70, h, "\xE2\x80\xA2 Lista");
    lista->tooltip("Lista con viñetas (Ctrl+L)");
    lista->clear_visible_focus();
    lista->callback([](Fl_Widget*, void* v) { deMenu(v)->alternarLista(false); deMenu(v)->textEditor_->take_focus(); }, this);
    x += 74;
    Fl_Button* numerada = new Fl_Button(x, y, 70, h, "1. Lista");
    numerada->tooltip("Lista numerada (Ctrl+Shift+L)");
    numerada->clear_visible_focus();
    numerada->callback([](Fl_Widget*, void* v) { deMenu(v)->alternarLista(true); deMenu(v)->textEditor_->take_focus(); }, this);
    x += 80;
    const char* ayudas[] = {"Alinear a la izquierda", "Centrar (Ctrl+E)", "Alinear a la derecha (Ctrl+R)",
                            "Justificar (Ctrl+J)"};
    for (int a = 0; a < 4; a++) {
        bAlinear_[a] = new BotonAlinear(x, y, h + 4, h, a);
        bAlinear_[a]->tooltip(ayudas[a]);
        bAlinear_[a]->clear_visible_focus();
        bAlinear_[a]->callback([](Fl_Widget* wd, void*) {
            Editor* e = deMenu(wd->parent()->user_data());
            int a = static_cast<int>(wd->argument());
            // el boton de la alineacion que ya tiene no la quita
            if (a == estilo::IZQUIERDA || e->alineacionDeLinea(e->textEditor_->insert_position()) != a)
                e->ponerAlineacion(a);
            else e->cursorMovido();
            e->textEditor_->take_focus();
        });
        bAlinear_[a]->argument(a);
        x += h + 6;
    }
    x += 6;
    const char* ayudasSangria[] = {"Reducir sangría (Ctrl+Shift+M)", "Aumentar sangría (Ctrl+M)"};
    for (int i = 0; i < 2; i++) {
        BotonSangria* b = new BotonSangria(x, y, h + 4, h, i == 1);
        b->tooltip(ayudasSangria[i]);
        b->clear_visible_focus();
        b->callback([](Fl_Widget* wd, void*) {
            Editor* e = deMenu(wd->parent()->user_data());
            e->cambiarSangria(static_cast<int>(wd->argument()));
            e->textEditor_->take_focus();
        });
        b->argument(i == 1 ? 1 : -1);
        x += h + 6;
    }
    x += 6;
    interlineado_ = new Fl_Choice(x, y, 58, h);
    interlineado_->add("1|1,5|2");
    interlineado_->value(0);
    interlineado_->tooltip("Interlineado: sencillo (Ctrl+1), 1,5 líneas (Ctrl+5) o doble (Ctrl+2)");
    interlineado_->callback([](Fl_Widget* wd, void* v) {
        deMenu(v)->ponerInterlineado(static_cast<Fl_Choice*>(wd)->value());
        deMenu(v)->textEditor_->take_focus();
    }, this);
    interlineado_->clear_visible_focus();
    x += 62;

    Fl_Box* resto = new Fl_Box(x + 6, y, 1, h);
    barra_->resizable(resto);
    barra_->end();
}

// ---- menus -----------------------------------------------------------------

void Editor::crearMenus() {
    gestor_->agregarMenuArchivo(menu_);
    menu_->add("Archivo/Imprimir...", FL_COMMAND + 'p', [](Fl_Widget*, void* v) { deMenu(v)->imprimir(); }, this);
    menu_->add("Archivo/Exportar a PDF...", 0, [](Fl_Widget*, void* v) { deMenu(v)->exportarPdf(); }, this,
               FL_MENU_DIVIDER);
    gestor_->agregarSalir(menu_);

    // Deshacer y rehacer son propios (texto y formato). Rehacer: Ctrl+Y como en los
    // otros programas; Ctrl+Shift+Z tambien funciona.
    menu_->add("Editar/Deshacer", FL_COMMAND + 'z', [](Fl_Widget*, void* v) { deMenu(v)->deshacer(); }, this);
    menu_->add("Editar/Rehacer", FL_COMMAND + 'y', [](Fl_Widget*, void* v) { deMenu(v)->rehacer(); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Editar/Rehacer (Ctrl+Shift+Z)", FL_COMMAND + FL_SHIFT + 'z', [](Fl_Widget*, void* v) { deMenu(v)->rehacer(); }, this, FL_MENU_INVISIBLE);   // el otro atajo comun
    menu_->add("Editar/Cortar", FL_COMMAND + 'x',
               [](Fl_Widget*, void* v) { static_cast<AreaTexto*>(v)->cortar(); }, textEditor_);
    menu_->add("Editar/Copiar", FL_COMMAND + 'c',
               [](Fl_Widget*, void* v) { static_cast<AreaTexto*>(v)->copiar(); }, textEditor_);
    menu_->add("Editar/Pegar", FL_COMMAND + 'v',
               [](Fl_Widget*, void* v) { static_cast<AreaTexto*>(v)->pegar(); }, textEditor_);
    menu_->add("Editar/Seleccionar todo", FL_COMMAND + 'a',
               [](Fl_Widget*, void* v) { static_cast<AreaTexto*>(v)->seleccionarTodo(); }, textEditor_,
               FL_MENU_DIVIDER);
    menu_->add("Editar/Buscar...", FL_COMMAND + 'f',
               [](Fl_Widget*, void* v) { deMenu(v)->buscar_->mostrar(false); }, this);
    menu_->add("Editar/Buscar siguiente", FL_F + 3,
               [](Fl_Widget*, void* v) { deMenu(v)->buscar_->siguiente(false); }, this);
    menu_->add("Editar/Buscar anterior", FL_SHIFT + FL_F + 3,
               [](Fl_Widget*, void* v) { deMenu(v)->buscar_->siguiente(true); }, this);
    menu_->add("Editar/Reemplazar...", FL_COMMAND + 'h',
               [](Fl_Widget*, void* v) { deMenu(v)->buscar_->mostrar(true); }, this);
    menu_->add("Editar/Ir a la línea...", FL_COMMAND + 'g',
               [](Fl_Widget*, void* v) { deMenu(v)->irALinea(); }, this);

    menu_->add("Formato/Negrita", FL_COMMAND + 'b', [](Fl_Widget*, void* v) { deMenu(v)->alternarBits(estilo::NEGRITA); }, this);
    menu_->add("Formato/Cursiva", FL_COMMAND + 'i', [](Fl_Widget*, void* v) { deMenu(v)->alternarBits(estilo::CURSIVA); }, this);
    menu_->add("Formato/Subrayado", FL_COMMAND + 'u', [](Fl_Widget*, void* v) { deMenu(v)->alternarBits(estilo::SUBRAYADO); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Formato/Párrafo normal", FL_ALT + '0', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::NORMAL); }, this);
    menu_->add("Formato/Título 1", FL_ALT + '1', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::TITULO1); }, this);
    menu_->add("Formato/Título 2", FL_ALT + '2', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::TITULO2); }, this);
    menu_->add("Formato/Título 3", FL_ALT + '3', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::TITULO3); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Formato/Lista con viñetas", FL_COMMAND + 'l', [](Fl_Widget*, void* v) { deMenu(v)->alternarLista(false); }, this);
    menu_->add("Formato/Lista numerada", FL_COMMAND + FL_SHIFT + 'l', [](Fl_Widget*, void* v) { deMenu(v)->alternarLista(true); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Formato/Alinear a la izquierda", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerAlineacion(estilo::IZQUIERDA); }, this);
    menu_->add("Formato/Centrar", FL_COMMAND + 'e', [](Fl_Widget*, void* v) { deMenu(v)->ponerAlineacion(estilo::CENTRO); }, this);
    menu_->add("Formato/Alinear a la derecha", FL_COMMAND + 'r', [](Fl_Widget*, void* v) { deMenu(v)->ponerAlineacion(estilo::DERECHA); }, this);
    menu_->add("Formato/Justificar", FL_COMMAND + 'j', [](Fl_Widget*, void* v) { deMenu(v)->ponerAlineacion(estilo::JUSTIFICADO); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Formato/Interlineado/Sencillo", FL_COMMAND + '1', [](Fl_Widget*, void* v) { deMenu(v)->ponerInterlineado(estilo::SENCILLO); }, this);
    menu_->add("Formato/Interlineado/1,5 líneas", FL_COMMAND + '5', [](Fl_Widget*, void* v) { deMenu(v)->ponerInterlineado(estilo::UNO_Y_MEDIO); }, this);
    menu_->add("Formato/Interlineado/Doble", FL_COMMAND + '2', [](Fl_Widget*, void* v) { deMenu(v)->ponerInterlineado(estilo::DOBLE); }, this);
    menu_->add("Formato/Sangría/Primera línea", 0, [](Fl_Widget*, void* v) { deMenu(v)->cambiarSangria(0); }, this);
    menu_->add("Formato/Sangría/Aumentar sangría", FL_COMMAND + 'm', [](Fl_Widget*, void* v) { deMenu(v)->cambiarSangria(1); }, this);
    menu_->add("Formato/Sangría/Reducir sangría", FL_COMMAND + FL_SHIFT + 'm', [](Fl_Widget*, void* v) { deMenu(v)->cambiarSangria(-1); }, this);
    menu_->add("Formato/Sangría/Sin sangría", 0, [](Fl_Widget*, void* v) { deMenu(v)->cambiarSangria(-2); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Formato/Números de página al imprimir", 0, [](Fl_Widget* w, void* v) {
        Editor* e = deMenu(v);
        e->numerosPagina_ = static_cast<Fl_Menu_Bar*>(w)->mvalue()->value() != 0;
        e->gestor_->marcarModificado();   // se guarda con el documento
    }, this, FL_MENU_TOGGLE | FL_MENU_VALUE);

    // Ctrl+F12 como en LibreOffice
    menu_->add("Tabla/Insertar tabla...", FL_COMMAND + FL_F + 12, [](Fl_Widget*, void* v) { deMenu(v)->dialogoInsertarTabla(); }, this,
               FL_MENU_DIVIDER);
    // estas solo valen dentro de una tabla (cursorMovido las activa)
    auto enTabla = [&](const char* ruta, Fl_Callback* cb, int flags = 0) {
        menu_->add(ruta, 0, cb, this, flags | FL_MENU_INACTIVE);
        itemsTabla_.push_back(ruta);
    };
    enTabla("Tabla/Insertar fila arriba", [](Fl_Widget*, void* v) { deMenu(v)->insertarFila(false); });
    enTabla("Tabla/Insertar fila abajo", [](Fl_Widget*, void* v) { deMenu(v)->insertarFila(true); });
    enTabla("Tabla/Insertar columna a la izquierda", [](Fl_Widget*, void* v) { deMenu(v)->insertarColumna(false); });
    enTabla("Tabla/Insertar columna a la derecha", [](Fl_Widget*, void* v) { deMenu(v)->insertarColumna(true); },
            FL_MENU_DIVIDER);
    enTabla("Tabla/Eliminar fila", [](Fl_Widget*, void* v) { deMenu(v)->eliminarFila(); });
    enTabla("Tabla/Eliminar columna", [](Fl_Widget*, void* v) { deMenu(v)->eliminarColumna(); });
    enTabla("Tabla/Eliminar tabla", [](Fl_Widget*, void* v) { deMenu(v)->eliminarTabla(); });

    Config& c = Config::global();
    int fuente = c.entero("texto.fuente", 0);
    for (int i = 0; i < 3; i++) {
        std::string ruta = std::string("Ver/Fuente/") + FUENTES[i].nombre;
        menu_->add(ruta.c_str(), 0, [](Fl_Widget* w, void* v) {
            Editor* e = deMenu(v);
            const Fl_Menu_Item* item = static_cast<Fl_Menu_Bar*>(w)->mvalue();
            for (int j = 0; j < 3; j++) if (std::string(item->label()) == FUENTES[j].nombre) e->fuente_ = j;
            Config::global().ponerEntero("texto.fuente", e->fuente_);
            e->aplicarFuente();
        }, this, FL_MENU_RADIO | (i == fuente ? FL_MENU_VALUE : 0));
    }
    menu_->add("Ver/Aumentar letra", FL_COMMAND + '=', [](Fl_Widget*, void* v) { deMenu(v)->cambiarTamano(1); }, this);
    menu_->add("Ver/Reducir letra", FL_COMMAND + '-', [](Fl_Widget*, void* v) { deMenu(v)->cambiarTamano(-1); }, this);
    menu_->add("Ver/Tamaño normal", FL_COMMAND + '0', [](Fl_Widget*, void* v) { deMenu(v)->cambiarTamano(0); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Ver/Barra de estado", 0, [](Fl_Widget* w, void* v) {
        Editor* e = deMenu(v);
        bool on = static_cast<Fl_Menu_Bar*>(w)->mvalue()->value() != 0;
        int W = e->window_->w(), H = e->window_->h();
        if (on) { e->estado_->show(); e->textEditor_->resize(0, ARRIBA, W, H - ARRIBA - ALTO_ESTADO); }
        else { e->estado_->hide(); e->textEditor_->resize(0, ARRIBA, W, H - ARRIBA); }
        e->window_->redraw();
        Config::global().ponerEntero("texto.estado", on);
    }, this, FL_MENU_TOGGLE | (c.entero("texto.estado", 1) ? FL_MENU_VALUE : 0));
    if (!c.entero("texto.estado", 1)) {
        estado_->hide();
        textEditor_->size(textEditor_->w(), textEditor_->h() + ALTO_ESTADO);
    }

    // Como en LibreOffice: F7 revisa palabra por palabra, Shift+F7 subraya mientras se escribe.
    menu_->add("Herramientas/Revisar ortografía...", FL_F + 7, [](Fl_Widget*, void* v) { deMenu(v)->revisor_->mostrar(); }, this);
    menu_->add("Herramientas/Subrayar errores de ortografía", FL_SHIFT + FL_F + 7, [](Fl_Widget* w, void* v) {
        Editor* e = deMenu(v);
        bool on = static_cast<Fl_Menu_Bar*>(w)->mvalue()->value() != 0;
        if (on && !e->ortografia_->activar()) {
            const_cast<Fl_Menu_Item*>(static_cast<Fl_Menu_Bar*>(w)->mvalue())->clear();
            fl_alert("%s", e->ortografia_->error().c_str());
            return;
        }
        if (!on) e->ortografia_->desactivar();
    }, this, FL_MENU_TOGGLE);
}

// Una entrada por estilo: fuente segun negrita/cursiva (los titulos siempre en negrita),
// tamano segun el tipo de parrafo y la linea (subrayado u ortografia).
void Editor::aplicarFuente() {
    if (tamano_ < 8) tamano_ = 8;
    if (tamano_ > 48) tamano_ = 48;
    Fl_Font base = FUENTES[fuente_].fuente;
    for (int i = 0; i < estilo::CANT_ESTILOS; i++) {
        char c = static_cast<char>('A' + i);
        int tipo = estilo::parrafo(c), bits = estilo::bits(c);
        int b = bits & (estilo::NEGRITA | estilo::CURSIVA);
        if (tipo != estilo::NORMAL) b |= estilo::NEGRITA;
        EstiloVista& e = tabla_[i];
        e.fuente = base + b;
        // los titulos con su tamano relativo al impreso (20, 16 y 13 pt sobre 11)
        static const double escala[] = {1.0, 20.0 / 11, 16.0 / 11, 13.0 / 11};
        e.tamano = static_cast<int>(tamano_ * escala[tipo] + 0.5);
        e.color = (tipo == estilo::TITULO1 || tipo == estilo::TITULO2) ? fl_rgb_color(20, 50, 110) : FL_BLACK;
        e.subrayado = (bits & estilo::SUBRAYADO) != 0;
        e.ortografia = estilo::ortografia(c);
    }
    textEditor_->estilos(tabla_, estilo::CANT_ESTILOS, tamano_);
}

void Editor::cambiarTamano(int delta) {
    tamano_ = delta == 0 ? TAMANO_NORMAL : tamano_ + delta;
    aplicarFuente();
    Config::global().ponerEntero("texto.tamano", tamano_);
    programarEstado();
}

void Editor::irALinea() {
    const char* r = fl_input("Ir a la línea:");
    if (!r) return;
    int n = std::atoi(r);
    if (n < 1) return;
    int pos = buffer_->skip_lines(0, n - 1);
    textEditor_->insert_position(pos);
    textEditor_->show_insert_position();
    textEditor_->take_focus();
    cursorMovido();
}

// ---- documento ---------------------------------------------------------------

DocTexto Editor::documento() const {
    DocTexto d;
    char* t = buffer_->text();   // copias nuevas: hay que liberarlas
    char* s = estilos_->text();
    d.texto = t;
    d.estilos = s;
    free(t);
    free(s);
    // las marcas de ortografia son solo de pantalla
    for (char& c : d.estilos) c = estilo::conOrtografia(c, false);
    d.normalizar();
    d.numerosPagina = numerosPagina_;
    d.formatoFinal = formatoFinal_;
    return d;
}

void Editor::ponerDocumento(const DocTexto& original) {
    // un documento que termina en una tabla lleva un parrafo vacio abajo, para poder
    // seguir escribiendo despues de ella (como en otros procesadores de texto)
    DocTexto d = original;
    // un byte nulo cortaria el texto al pasarlo a FLTK (y se perderia lo que sigue)
    if (d.texto.find('\0') != std::string::npos) {
        std::string t, e;
        for (size_t i = 0; i < d.texto.size(); i++)
            if (d.texto[i]) { t += d.texto[i]; e += i < d.estilos.size() ? d.estilos[i] : d.estilos.empty() ? 'A' : d.estilos.back(); }
        d.texto.swap(t);
        d.estilos.swap(e);
    }
    codificacionTxt_ = utf8::UTF8;
#ifdef _WIN32
    crlfTxt_ = true;
#else
    crlfTxt_ = false;
#endif
    size_t ultimo = d.texto.rfind('\n');
    ultimo = ultimo == std::string::npos ? 0 : ultimo + 1;
    if (estilo::esFila(d.texto, ultimo, d.texto.size())) {
        d.texto += '\n';
        d.estilos += estilo::codigoSalto(estilo::NORMAL, d.formatoFinal);
        d.formatoFinal = 0;
    }
    cargando_ = true;
    estilos_->text(d.estilos.c_str());
    buffer_->text(d.texto.c_str());
    cargando_ = false;
    vaciarHistorial();
    textEditor_->insert_position(0);
    bitsPendientes_ = 0;
    tipoLineaFinal_ = 0;
    numerosPagina_ = d.numerosPagina;
    formatoFinal_ = d.formatoFinal;
    if (Fl_Menu_Item* m = const_cast<Fl_Menu_Item*>(menu_->find_item("Formato/Números de página al imprimir"))) {
        if (numerosPagina_) m->set(); else m->clear();
    }
    contarPalabras_ = true;
    cursorMovido();
    ortografia_->revisarTodo();
}

// Tipo de parrafo de la linea donde esta pos, sin contar los bytes [excluirIni, excluirFin).
int Editor::tipoDeLinea(int pos, int excluirIni, int excluirFin) const {
    int ini = buffer_->line_start(pos), fin = buffer_->line_end(pos);
    for (int i = ini; i < fin; i++) {
        if (i >= excluirIni && i < excluirFin) continue;
        return estilo::parrafo(estilos_->byte_at(i));
    }
    // Linea vacia: su tipo lo guarda el salto de linea que la termina; si es la
    // ultima linea (sin salto), lo que se eligio para ella.
    if (fin < buffer_->length() && !(fin >= excluirIni && fin < excluirFin)) return estilo::parrafo(estilos_->byte_at(fin));
    if (fin >= buffer_->length()) return tipoLineaFinal_;
    return estilo::NORMAL;
}

void Editor::normalizarLinea(int pos, int formato) {
    int ini = buffer_->line_start(pos), fin = buffer_->line_end(pos);
    int tipo = ini < fin ? estilo::parrafo(estilos_->byte_at(ini)) : estilo::NORMAL;
    std::string nuevo;
    bool cambio = false;
    int hasta = fin < buffer_->length() ? fin + 1 : fin;   // incluye el salto de linea
    for (int i = ini; i < hasta; i++) {
        char c = estilos_->byte_at(i);
        char n = (i == fin) ? estilo::codigoSalto(tipo, formato >= 0 ? formato : estilo::formato(c))
                            : estilo::conParrafo(c, tipo);
        if (n != c) cambio = true;
        nuevo += n;
    }
    if (cambio) cambiarEstilos(ini, hasta, nuevo);
    if (formato >= 0 && fin >= buffer_->length()) ponerFormatoFinal(formato);
}

// Los estilos guardados en el historial van sin las marcas de ortografia (son solo
// de pantalla): al deshacer, el corrector vuelve a revisar la zona.
static std::string sinOrtografia(const char* s, size_t n) {
    std::string r(s ? s : "", s ? n : 0);
    for (char& c : r) c = estilo::conOrtografia(c, false);
    return r;
}

void Editor::cb_modificado(int pos, int nInserted, int nDeleted, int, const char* deleted, void* v) {
    Editor* e = static_cast<Editor*>(v);
    if (!nInserted && !nDeleted) return;
    e->contarPalabras_ = true;
    e->programarEstado();
    if (e->cargando_) return;

    // Deshacer o rehacer: el formato es exactamente el guardado.
    if (e->aplicandoHistorial_) {
        if (nDeleted) e->estilos_->remove(pos, pos + nDeleted);
        if (nInserted) e->estilos_->insert(pos, e->estilosPendientes_->c_str());
        e->ortografia_->cambio(pos, nInserted);
        if (e->gestor_) e->gestor_->marcarModificado();
        return;
    }

    // Mantener el buffer de estilos del mismo largo que el texto. Cada parte va al
    // historial en el orden en que se hace (borrar, normalizar la linea, insertar),
    // asi deshacer la recorre al reves y deja todo exactamente como estaba.
    if (nDeleted) {
        Paso p{false, pos, "", "", "", ""};
        p.borrado.assign(deleted ? deleted : "", deleted ? nDeleted : 0);
        char* s = e->estilos_->text_range(pos, pos + nDeleted);
        p.borradoEst = sinOrtografia(s, nDeleted);
        free(s);
        e->estilos_->remove(pos, pos + nDeleted);
        // al unir dos parrafos queda el formato del primero (el de su salto borrado)
        size_t primerSalto = p.borrado.find('\n');
        int formatoUnion = primerSalto != std::string::npos ? estilo::formato(p.borradoEst[primerSalto]) : -1;
        // el buffer ya no tiene el texto borrado: si FLTK no lo paso, no se puede guardar
        bool salto = p.borrado.size() != static_cast<size_t>(nDeleted) || primerSalto != std::string::npos;
        if (p.borrado.size() == static_cast<size_t>(nDeleted)) e->registrar(std::move(p));
        else e->vaciarHistorial();
        if (salto || pos - e->buffer_->line_start(pos) <= 5) e->pedirRenumerar(pos, pos);
        e->normalizarLinea(pos, formatoUnion);   // si se borro un salto de linea, se unieron dos parrafos
    }
    if (nInserted) {
        int tipo = e->tipoDeLinea(pos, pos, pos + nInserted);
        int bits = e->sinFormato_ ? 0 : e->bitsPendientes_;
        // los parrafos nuevos tienen el formato del parrafo donde se escribe (su salto
        // de linea todavia esta en estilos_ en la posicion de antes de insertar)
        int finLinea = e->buffer_->line_end(pos + nInserted);
        int formato = finLinea < e->buffer_->length() ? estilo::formato(e->estilos_->byte_at(finLinea - nInserted))
                                                      : e->formatoFinal_;
        std::string s;
        s.reserve(nInserted);
        for (int i = 0; i < nInserted; i++)
            s += e->buffer_->byte_at(pos + i) == '\n' ? estilo::codigoSalto(tipo, formato) : estilo::codigo(tipo, bits);
        e->estilos_->insert(pos, s.c_str());
        Paso p{false, pos, "", "", "", s};
        char* t = e->buffer_->text_range(pos, pos + nInserted);
        p.insertado.assign(t, nInserted);
        free(t);
        if (p.insertado.find('\n') != std::string::npos || pos - e->buffer_->line_start(pos) <= 5)
            e->pedirRenumerar(pos, pos + nInserted);
        e->registrar(std::move(p));
        // Enter al final de un titulo: la linea nueva es un parrafo normal.
        if (nInserted == 1 && e->buffer_->byte_at(pos) == '\n' && tipo != estilo::NORMAL) {
            int sig = pos + 1;
            if (sig >= e->buffer_->length()) e->tipoLineaFinal_ = estilo::NORMAL;
            else if (e->buffer_->byte_at(sig) == '\n')
                e->cambiarEstilos(sig, sig + 1, std::string(1, estilo::conParrafo(e->estilos_->byte_at(sig), estilo::NORMAL)));
        }
    }
    e->ortografia_->cambio(pos, nInserted);
    if (e->gestor_) e->gestor_->marcarModificado();
}

// ---- deshacer y rehacer --------------------------------------------------------

namespace {
const size_t MAX_GRUPOS = 1000;
const size_t MAX_BYTES_HISTORIAL = 8u << 20;   // 8 MB: en un equipo de 2 GB alcanza y sobra
size_t bytesPaso(const std::string& a, const std::string& b, const std::string& c, const std::string& d) {
    return 64 + a.size() + b.size() + c.size() + d.size();
}
}

void Editor::cambiarEstilos(int ini, int fin, const std::string& nuevo) {
    char* s = estilos_->text_range(ini, fin);
    std::string antes = sinOrtografia(s, fin - ini), despues = sinOrtografia(nuevo.c_str(), nuevo.size());
    free(s);
    estilos_->replace(ini, fin, nuevo.c_str());
    textEditor_->redisplay_range(ini, fin);
    if (antes != despues) registrar(Paso{true, ini, "", antes, "", despues});
}

void Editor::registrar(Paso p) {
    if (aplicandoHistorial_ || cargando_) return;
    if (!grupoAbierto_) {
        deshacer_.emplace_back();
        grupoAbierto_ = true;
        // el grupo se cierra cuando el bucle de eventos vuelve a correr
        Fl::add_timeout(0.0, cb_cerrarGrupo, this);
    }
    if (!rehacer_.empty()) {
        for (const Grupo& g : rehacer_) bytesHistorial_ -= g.bytes;
        rehacer_.clear();
    }
    size_t b = bytesPaso(p.borrado, p.borradoEst, p.insertado, p.insertadoEst);
    deshacer_.back().pasos.push_back(std::move(p));
    deshacer_.back().bytes += b;
    bytesHistorial_ += b;
}

void Editor::cb_cerrarGrupo(void* v) { static_cast<Editor*>(v)->cerrarGrupo(); }

void Editor::cerrarGrupo() {
    Fl::remove_timeout(cb_cerrarGrupo, this);
    if (!grupoAbierto_) return;
    if (renumerarPendiente_) renumerar();   // entra en este mismo grupo
    grupoAbierto_ = false;
    if (!deshacer_.empty() && deshacer_.back().pasos.empty()) { deshacer_.pop_back(); return; }

    // Lo que se escribe (o se borra) seguido se junta en un paso por palabra.
    if (deshacer_.size() >= 2) {
        Grupo& g = deshacer_.back();
        Grupo& ant = deshacer_[deshacer_.size() - 2];
        if (g.pasos.size() == 1 && ant.pasos.size() == 1 && !g.pasos[0].soloEstilo && !ant.pasos[0].soloEstilo) {
            Paso& n = g.pasos[0];
            Paso& a = ant.pasos[0];
            auto corto = [](const std::string& s) { return !s.empty() && s.size() <= 4 && s.find('\n') == std::string::npos; };
            bool junta = false;
            if (n.borrado.empty() && a.borrado.empty() && corto(n.insertado) && !a.insertado.empty() &&
                a.insertado.find('\n') == std::string::npos &&
                n.pos == a.pos + static_cast<int>(a.insertado.size()) &&
                !(a.insertado.back() == ' ' && n.insertado != " ")) {   // escribir: una palabra por paso
                a.insertado += n.insertado;
                a.insertadoEst += n.insertadoEst;
                junta = true;
            } else if (n.insertado.empty() && a.insertado.empty() && corto(n.borrado) && !a.borrado.empty() &&
                       a.borrado.find('\n') == std::string::npos) {
                if (n.pos + static_cast<int>(n.borrado.size()) == a.pos) {   // Retroceso
                    a.pos = n.pos;
                    a.borrado = n.borrado + a.borrado;
                    a.borradoEst = n.borradoEst + a.borradoEst;
                    junta = true;
                } else if (n.pos == a.pos) {                                  // Suprimir
                    a.borrado += n.borrado;
                    a.borradoEst += n.borradoEst;
                    junta = true;
                }
            }
            if (junta) {
                ant.bytes += g.bytes;
                deshacer_.pop_back();
            }
        }
    }
    // Tope de memoria: se olvidan los pasos mas viejos (siempre queda el ultimo).
    size_t quitar = 0;
    while (deshacer_.size() - quitar > 1 &&
           (deshacer_.size() - quitar > MAX_GRUPOS || bytesHistorial_ > MAX_BYTES_HISTORIAL)) {
        bytesHistorial_ -= deshacer_[quitar].bytes;
        quitar++;
    }
    if (quitar) deshacer_.erase(deshacer_.begin(), deshacer_.begin() + quitar);
}

void Editor::aplicarGrupo(const Grupo& g, bool atras) {
    aplicandoHistorial_ = true;
    int cursor = -1;
    auto aplicar = [&](const Paso& p, bool haciaAtras) {
        const std::string& quitar = haciaAtras ? p.insertado : p.borrado;
        const std::string& poner = haciaAtras ? p.borrado : p.insertado;
        const std::string& ponerEst = haciaAtras ? p.borradoEst : p.insertadoEst;
        if (p.soloEstilo && p.pos < 0) {   // formato de la ultima linea
            formatoFinal_ = (haciaAtras ? p.borradoEst : p.insertadoEst)[0] - '0';
            textEditor_->ponerFinal(tipoLineaFinal_, formatoFinal_);
            if (cursor < 0) cursor = buffer_->length();
        } else if (p.soloEstilo) {
            size_t largo = (haciaAtras ? p.insertadoEst : p.borradoEst).size();
            estilos_->replace(p.pos, p.pos + static_cast<int>(largo), ponerEst.c_str());
            textEditor_->redisplay_range(p.pos, p.pos + static_cast<int>(ponerEst.size()));
            ortografia_->cambio(p.pos, static_cast<int>(ponerEst.size()));
            if (cursor < 0) cursor = p.pos;
        } else {
            estilosPendientes_ = &ponerEst;
            buffer_->replace(p.pos, p.pos + static_cast<int>(quitar.size()), poner.c_str(), static_cast<int>(poner.size()));
            estilosPendientes_ = nullptr;
            cursor = p.pos + static_cast<int>(poner.size());
        }
    };
    if (atras) for (auto it = g.pasos.rbegin(); it != g.pasos.rend(); ++it) aplicar(*it, true);
    else for (const Paso& p : g.pasos) aplicar(p, false);
    aplicandoHistorial_ = false;
    buffer_->unselect();
    if (cursor >= 0) {
        textEditor_->insert_position(std::min(cursor, buffer_->length()));
        textEditor_->show_insert_position();
    }
    if (gestor_) gestor_->marcarModificado();
    cursorMovido();
}

void Editor::deshacer() {
    cerrarGrupo();
    if (deshacer_.empty()) return;
    Grupo g = std::move(deshacer_.back());
    deshacer_.pop_back();
    aplicarGrupo(g, true);
    rehacer_.push_back(std::move(g));
}

void Editor::rehacer() {
    cerrarGrupo();
    if (rehacer_.empty()) return;
    Grupo g = std::move(rehacer_.back());
    rehacer_.pop_back();
    aplicarGrupo(g, false);
    deshacer_.push_back(std::move(g));
}

void Editor::vaciarHistorial() {
    Fl::remove_timeout(cb_cerrarGrupo, this);
    grupoAbierto_ = false;
    deshacer_.clear();
    rehacer_.clear();
    bytesHistorial_ = 0;
    renumerarPendiente_ = false;
}

// ---- listas numeradas ----------------------------------------------------------

size_t Editor::prefijoEn(int linea, int* numero) const {
    if (numero) *numero = 0;
    if (textEditor_->enFila(linea)) return 0;   // una fila de tabla nunca es lista
    int fin = std::min(buffer_->line_end(linea), linea + 8);
    if (fin <= linea) return 0;
    char* t = buffer_->text_range(linea, fin);
    std::string s(t);
    free(t);
    int n = 0;
    size_t r = estilo::prefijoLista(s, 0, &n);
    // un titulo que empieza con "1. " esta numerado a mano: no es lista
    if (n && estilo::parrafo(estilos_->byte_at(linea)) != estilo::NORMAL) return 0;
    if (numero) *numero = n;
    return r;
}

void Editor::pedirRenumerar(int ini, int fin) {
    if (renumerando_) return;
    if (!renumerarPendiente_) { renumerarIni_ = ini; renumerarFin_ = fin; }
    else { renumerarIni_ = std::min(renumerarIni_, ini); renumerarFin_ = std::max(renumerarFin_, fin); }
    renumerarPendiente_ = true;
}

// Cada lista numerada (parrafos numerados seguidos) cuenta de uno en uno desde
// su primer elemento: asi una lista puede empezar en 5, pero no saltarse numeros.
void Editor::renumerar() {
    renumerarPendiente_ = false;
    int largo = buffer_->length();
    int a = buffer_->line_start(std::clamp(renumerarIni_, 0, largo));
    int b = buffer_->line_end(std::clamp(renumerarFin_, 0, largo));
    if (a > 0) a = buffer_->line_start(a - 1);              // la linea de arriba
    if (b < largo) b = buffer_->line_end(b + 1);            // y la de abajo
    int n = 0;
    while (a > 0 && prefijoEn(buffer_->line_start(a - 1), &n) && n) a = buffer_->line_start(a - 1);

    renumerando_ = true;
    bool antes = sinFormato_;
    sinFormato_ = true;
    int esperado = 0;   // 0: no estamos en una lista numerada
    for (int p = a; p <= buffer_->length(); p = buffer_->line_end(p) + 1) {
        int num = 0;
        prefijoEn(p, &num);
        if (!num) {
            esperado = 0;
            if (p > b) break;
        } else if (!esperado) {
            esperado = num + 1;
        } else {
            if (num != esperado) {
                int cifras = static_cast<int>(std::to_string(num).size());
                std::string nuevo = std::to_string(esperado);
                buffer_->replace(p, p + cifras, nuevo.c_str());
                b += static_cast<int>(nuevo.size()) - cifras;
            }
            esperado++;
        }
        if (buffer_->line_end(p) >= buffer_->length()) break;
    }
    sinFormato_ = antes;
    renumerando_ = false;
}

// Enter en un elemento de lista: el parrafo nuevo sigue la lista ("• " o el numero
// siguiente). En un elemento vacio, Enter termina la lista (quita la viñeta).
bool Editor::enterEnLista() {
    int a, b;
    if (buffer_->selection_position(&a, &b) && a != b) return false;
    int pos = textEditor_->insert_position();
    int ini = buffer_->line_start(pos);
    int numero = 0;
    size_t pref = prefijoEn(ini, &numero);
    if (!pref || pos < ini + static_cast<int>(pref)) return false;
    if (buffer_->line_end(pos) == ini + static_cast<int>(pref)) {
        sinFormato_ = true;
        buffer_->remove(ini, ini + static_cast<int>(pref));
        sinFormato_ = false;
        textEditor_->insert_position(ini);
    } else {
        textEditor_->insert("\n");
        sinFormato_ = true;
        textEditor_->insert(numero ? estilo::prefijoNumero(numero + 1).c_str() : estilo::VINETA);
        sinFormato_ = false;
    }
    textEditor_->show_insert_position();
    return true;
}

// ---- tablas ---------------------------------------------------------------------

bool Editor::tablaEn(int pos, int& primera, int& fin) const {
    if (!textEditor_->enFila(pos)) return false;
    primera = buffer_->line_start(pos);
    while (primera > 0 && textEditor_->enFila(primera - 1)) primera = buffer_->line_start(primera - 1);
    fin = buffer_->line_end(pos);
    while (fin < buffer_->length() && textEditor_->enFila(fin + 1)) fin = buffer_->line_end(fin + 1);
    return true;
}

std::vector<int> Editor::filasDe(int primera, int fin) const {
    std::vector<int> v;
    for (int p = primera; p <= fin; p = buffer_->line_end(p) + 1) {
        v.push_back(p);
        if (buffer_->line_end(p) >= fin) break;
    }
    return v;
}

int Editor::columnaEn(int pos) const {
    int c = 0;
    for (int i = buffer_->line_start(pos); i < pos; i++) if (buffer_->byte_at(i) == estilo::CELDA) c++;
    return c;
}

int Editor::inicioCelda(int fila, int columna) const {
    int le = buffer_->line_end(fila), i = fila;
    for (int k = 0; k < columna; k++) {
        while (i < le && buffer_->byte_at(i) != estilo::CELDA) i++;
        if (i >= le) return le;
        i++;
    }
    return i;
}

int Editor::finCelda(int inicio) const {
    int le = buffer_->line_end(inicio), i = inicio;
    while (i < le && buffer_->byte_at(i) != estilo::CELDA) i++;
    return i;
}

int Editor::celdasDeFila(int fila) const {
    int n = 1;
    for (int i = fila, le = buffer_->line_end(fila); i < le; i++) if (buffer_->byte_at(i) == estilo::CELDA) n++;
    return n;
}

// Enter en una tabla: una celda no puede tener dos parrafos, asi que agrega una
// fila abajo. En una fila vacia, la fila pasa a ser un parrafo (como Enter en un
// elemento de lista vacio): asi se sale de la tabla.
bool Editor::enterEnTabla() {
    if (!textEditor_->enFila(textEditor_->insert_position())) return false;
    textEditor_->borrarSeleccion();
    int pos = textEditor_->insert_position();
    int ls = buffer_->line_start(pos), le = buffer_->line_end(pos);
    bool vacia = true;
    for (int i = ls; i < le && vacia; i++) if (buffer_->byte_at(i) != estilo::CELDA) vacia = false;
    if (!vacia) { insertarFila(true); return true; }
    buffer_->remove(ls, le);
    textEditor_->insert_position(ls);
    textEditor_->show_insert_position();
    return true;
}

namespace {
// La casilla de un Fl_Spinner se queda con Enter (cuando = FL_WHEN_ENTER_KEY) y el
// boton de aceptar no lo recibe. Asi Enter llega al boton; el numero se lee de la
// casilla al aceptar.
Fl_Input* casilla(Fl_Spinner& s) { return s.children() ? dynamic_cast<Fl_Input*>(s.child(0)) : nullptr; }
void enterAlBoton(Fl_Spinner& s) { if (Fl_Input* c = casilla(s)) c->when(FL_WHEN_RELEASE); }
int numeroDe(Fl_Spinner& s) {
    int v = casilla(s) ? std::atoi(casilla(s)->value()) : static_cast<int>(s.value());
    return std::clamp(v, static_cast<int>(s.minimum()), static_cast<int>(s.maximum()));
}

// Columnas y filas de una tabla nueva; se recuerdan mientras el programa esta abierto.
bool pedirTamanoTabla(Fl_Window* padre, int& columnas, int& filas) {
    Fl_Window d(250, 130, "Insertar tabla");
    Fl_Spinner col(100, 15, 70, 25, "Columnas:");
    col.range(2, 20);
    col.step(1);
    col.value(columnas);
    Fl_Spinner fil(100, 50, 70, 25, "Filas:");
    fil.range(1, 500);
    fil.step(1);
    fil.value(filas);
    enterAlBoton(col);
    enterAlBoton(fil);
    Fl_Button cancelar(40, 92, 95, 28, "Cancelar");
    Fl_Return_Button aceptar(145, 92, 95, 28, "Insertar");
    d.end();
    d.set_modal();
    if (padre) d.position(padre->x() + (padre->w() - d.w()) / 2, padre->y() + (padre->h() - d.h()) / 3);
    int resultado = 0;
    cancelar.callback([](Fl_Widget* w, void* r) { *static_cast<int*>(r) = 2; w->window()->hide(); }, &resultado);
    aceptar.callback([](Fl_Widget* w, void* r) { *static_cast<int*>(r) = 1; w->window()->hide(); }, &resultado);
    d.show();
    while (d.shown()) Fl::wait();
    if (resultado != 1) return false;
    columnas = numeroDe(col);
    filas = numeroDe(fil);
    return true;
}
}  // namespace

void Editor::dialogoInsertarTabla() {
    if (textEditor_->enFila(textEditor_->insert_position())) {
        fl_message("Una tabla no puede ir dentro de otra.\nPara agregar filas o columnas, use el menú Tabla.");
        return;
    }
    static int columnas = 3, filas = 3;
    if (!pedirTamanoTabla(window_, columnas, filas)) return;
    insertarTabla(estilo::tablaVacia(filas, columnas));
    textEditor_->take_focus();
}

// La tabla va en parrafos propios: si el cursor esta a mitad de un parrafo, lo
// parte. Al final del documento deja un parrafo vacio abajo, para poder seguir
// escribiendo despues de la tabla.
void Editor::insertarTabla(const std::string& filas) {
    textEditor_->borrarSeleccion();
    int pos = textEditor_->insert_position();
    if (textEditor_->enFila(pos)) return;
    int ls = buffer_->line_start(pos), le = buffer_->line_end(pos);
    std::string t = filas;
    int ini = pos;
    if (pos > ls) { t = "\n" + t; ini++; }
    if (pos < le || le >= buffer_->length()) t += "\n";
    sinFormato_ = true;
    buffer_->insert(pos, t.c_str());
    sinFormato_ = false;
    // las filas son parrafos normales, alineados a la izquierda
    int hasta = std::min(ini + static_cast<int>(filas.size()) + 1, buffer_->length());
    std::string nuevo;
    for (int i = ini; i < hasta; i++)
        nuevo += buffer_->byte_at(i) == '\n' ? estilo::codigoSalto(estilo::NORMAL, 0)
                                             : estilo::conParrafo(estilos_->byte_at(i), estilo::NORMAL);
    cambiarEstilos(ini, hasta, nuevo);
    textEditor_->redisplay_range(ini, hasta);
    textEditor_->insert_position(ini);
    textEditor_->show_insert_position();
}

void Editor::insertarFila(bool abajo) {
    int pos = textEditor_->insert_position();
    if (!textEditor_->enFila(pos)) return;
    int ls = buffer_->line_start(pos), le = buffer_->line_end(pos);
    std::string fila(celdasDeFila(ls) - 1, estilo::CELDA);
    sinFormato_ = true;
    if (abajo) buffer_->insert(le, ("\n" + fila).c_str());
    else buffer_->insert(ls, (fila + "\n").c_str());
    sinFormato_ = false;
    textEditor_->insert_position(abajo ? le + 1 : ls);
    textEditor_->show_insert_position();
}

void Editor::insertarColumna(bool derecha) {
    int pos = textEditor_->insert_position();
    int primera, fin;
    if (!tablaEn(pos, primera, fin)) return;
    int c = columnaEn(pos), filaCursor = buffer_->line_start(pos);
    std::vector<int> filas = filasDe(primera, fin);
    int cursor = pos;
    const char sep[2] = {estilo::CELDA, 0};
    sinFormato_ = true;
    // de atras hacia adelante: cada separador nuevo corre lo que esta despues
    for (size_t k = filas.size(); k-- > 0;) {
        int ci = inicioCelda(filas[k], c);
        int en = derecha ? finCelda(ci) : ci;
        buffer_->insert(en, sep);
        // el cursor va a la celda nueva; los separadores de las filas de arriba lo corren uno cada una
        if (filas[k] == filaCursor) cursor = (derecha ? en + 1 : en) + static_cast<int>(k);
    }
    sinFormato_ = false;
    textEditor_->insert_position(cursor);
    textEditor_->show_insert_position();
}

void Editor::eliminarFila() {
    int pos = textEditor_->insert_position();
    if (!textEditor_->enFila(pos)) return;
    int ls = buffer_->line_start(pos), le = buffer_->line_end(pos);
    if (le < buffer_->length()) { buffer_->remove(ls, le + 1); textEditor_->insert_position(ls); }
    else if (ls > 0) { buffer_->remove(ls - 1, le); textEditor_->insert_position(ls - 1); }
    else { buffer_->remove(ls, le); textEditor_->insert_position(ls); }
    textEditor_->show_insert_position();
}

// Con dos columnas, la tabla deja de serlo: cada fila queda como un parrafo.
void Editor::eliminarColumna() {
    int pos = textEditor_->insert_position();
    int primera, fin;
    if (!tablaEn(pos, primera, fin)) return;
    int c = columnaEn(pos);
    std::vector<int> filas = filasDe(primera, fin);
    size_t kCursor = 0;
    for (size_t k = 0; k < filas.size(); k++) if (filas[k] == buffer_->line_start(pos)) kCursor = k;
    for (size_t k = filas.size(); k-- > 0;) {
        int n = celdasDeFila(filas[k]);
        if (c >= n || n < 2) continue;
        int ci = inicioCelda(filas[k], c), cf = finCelda(ci);
        if (c > 0) buffer_->remove(ci - 1, cf);   // con el separador de antes
        else buffer_->remove(ci, cf + 1);         // con el de despues
    }
    // el cursor, en la misma fila, en la celda que quedo en su lugar
    int fila = primera;
    for (size_t k = 0; k < kCursor; k++) fila = buffer_->line_end(fila) + 1;
    int n = celdasDeFila(fila);
    textEditor_->insert_position(inicioCelda(fila, std::min(c, n - 1)));
    textEditor_->show_insert_position();
}

void Editor::eliminarTabla() {
    int primera, fin;
    if (!tablaEn(textEditor_->insert_position(), primera, fin)) return;
    if (fin < buffer_->length()) { buffer_->remove(primera, fin + 1); textEditor_->insert_position(primera); }
    else if (primera > 0) { buffer_->remove(primera - 1, fin); textEditor_->insert_position(primera - 1); }
    else { buffer_->remove(primera, fin); textEditor_->insert_position(0); }
    textEditor_->show_insert_position();
}

// ---- formato -------------------------------------------------------------------

void Editor::alternarBits(int bit) {
    int ini, fin;
    if (!buffer_->selection_position(&ini, &fin) || ini == fin) {
        // sin seleccion: cambia el formato de lo proximo que se escriba
        bitsPendientes_ ^= bit;   // cursorMovido no lo pisa: el cursor no se movio
        cursorMovido();
        return;
    }
    bool todos = true;
    for (int i = ini; i < fin; i++)
        if (buffer_->byte_at(i) != '\n' && !(estilo::bits(estilos_->byte_at(i)) & bit)) { todos = false; break; }
    std::string nuevo;
    for (int i = ini; i < fin; i++) {
        char c = estilos_->byte_at(i);
        if (buffer_->byte_at(i) == '\n') { nuevo += c; continue; }
        int b = estilo::bits(c);
        nuevo += estilo::conBits(c, todos ? (b & ~bit) : (b | bit));
    }
    cambiarEstilos(ini, fin, nuevo);
    textEditor_->redisplay_range(ini, fin);
    bitsPendientes_ = todos ? (bitsPendientes_ & ~bit) : (bitsPendientes_ | bit);
    gestor_->marcarModificado();
    cursorMovido();
}

void Editor::rangoDeLineas(int& ini, int& fin) const {
    int a, b;
    if (buffer_->selection_position(&a, &b) && a != b) {
        ini = buffer_->line_start(a);
        fin = buffer_->line_end(b > a && buffer_->byte_at(b - 1) == '\n' ? b - 1 : b);
    } else {
        int p = textEditor_->insert_position();
        ini = buffer_->line_start(p);
        fin = buffer_->line_end(p);
    }
}

void Editor::ponerTipoParrafo(int tipo) {
    int ini, fin;
    rangoDeLineas(ini, fin);
    if (fin >= buffer_->length()) tipoLineaFinal_ = tipo;
    int hasta = fin < buffer_->length() ? fin + 1 : fin;
    std::string nuevo;
    bool fila = textEditor_->enFila(ini);
    for (int i = ini; i < hasta; i++) {
        if (i > ini && buffer_->byte_at(i - 1) == '\n') fila = textEditor_->enFila(i);
        // las filas de tabla quedan como parrafo normal
        nuevo += fila ? estilos_->byte_at(i) : estilo::conParrafo(estilos_->byte_at(i), tipo);
    }
    cambiarEstilos(ini, hasta, nuevo);
    textEditor_->redisplay_range(ini, hasta);
    gestor_->marcarModificado();
    cursorMovido();
}

int Editor::formatoDeLinea(int pos) const {
    int fin = buffer_->line_end(pos);
    return fin < buffer_->length() ? estilo::formato(estilos_->byte_at(fin)) : formatoFinal_;
}

int Editor::alineacionDeLinea(int pos) const { return estilo::alineacionDe(formatoDeLinea(pos)); }

void Editor::ponerFormatoFinal(int f) {
    if (f == formatoFinal_) return;
    registrar(Paso{true, -1, "", std::string(1, static_cast<char>('0' + formatoFinal_)), "",
                   std::string(1, static_cast<char>('0' + f))});
    formatoFinal_ = f;
    textEditor_->ponerFinal(tipoLineaFinal_, formatoFinal_);
}

std::vector<int> Editor::finalesSeleccion() const {
    int ini, fin;
    rangoDeLineas(ini, fin);
    std::vector<int> finales;   // donde termina cada linea
    for (int p = ini; p <= fin; p = buffer_->line_end(p) + 1) {
        finales.push_back(buffer_->line_end(p));
        if (buffer_->line_end(p) >= buffer_->length()) break;
    }
    return finales;
}

void Editor::cambiarFormato(const std::vector<int>& finales, const std::function<int(int)>& nuevo) {
    for (int f : finales) {
        int viejo = formatoDeLinea(f), n = nuevo(viejo);
        if (n == viejo) continue;
        if (f < buffer_->length()) cambiarEstilos(f, f + 1, std::string(1, estilo::conFormato(estilos_->byte_at(f), n)));
        else ponerFormatoFinal(n);
    }
    gestor_->marcarModificado();
    cursorMovido();
}

void Editor::ponerAlineacion(int a) {
    std::vector<int> finales = finalesSeleccion();
    // Ctrl+E sobre lo que ya esta centrado lo vuelve a la izquierda (como en Word)
    bool todas = true;
    for (int f : finales) if (alineacionDeLinea(f) != a) todas = false;
    if (todas) a = estilo::IZQUIERDA;
    cambiarFormato(finales, [a](int f) { return (f & ~3) | a; });
}

void Editor::ponerInterlineado(int i) {
    cambiarFormato(finalesSeleccion(), [i](int f) {
        return estilo::formatoCon(estilo::alineacionDe(f), i, estilo::sangriaDe(f));
    });
}

// paso: +1 aumentar, -1 reducir, 0 primera linea (o quitarla), -2 sin sangria.
// Las listas no cambian: tienen la sangria de su viñeta.
void Editor::cambiarSangria(int paso) {
    std::vector<int> finales;
    for (int f : finalesSeleccion())
        if (!prefijoEn(buffer_->line_start(f), nullptr) && !textEditor_->enFila(f)) finales.push_back(f);
    bool todasPrimera = !finales.empty();
    for (int f : finales) if (estilo::sangriaDe(formatoDeLinea(f)) != estilo::PRIMERA_LINEA) todasPrimera = false;
    cambiarFormato(finales, [paso, todasPrimera](int f) {
        int s = estilo::sangriaDe(f);
        if (paso == 0) s = todasPrimera ? estilo::SIN_SANGRIA : estilo::PRIMERA_LINEA;
        else if (paso == -2) s = estilo::SIN_SANGRIA;
        else if (paso > 0) s = s == estilo::IZQUIERDA_1 || s == estilo::IZQUIERDA_2 ? estilo::IZQUIERDA_2 : estilo::IZQUIERDA_1;
        else s = s == estilo::IZQUIERDA_2 ? estilo::IZQUIERDA_1 : estilo::SIN_SANGRIA;
        return estilo::formatoCon(estilo::alineacionDe(f), estilo::interlineadoDe(f), s);
    });
}

void Editor::alternarLista(bool numerada) {
    int ini, fin;
    rangoDeLineas(ini, fin);
    // Si todas las lineas ya son de esa clase de lista, se quita; si no, todas pasan
    // a serlo (una viñeta se cambia por numero y al reves).
    std::vector<int> inicios;
    for (int p = ini; p <= fin; p = buffer_->line_end(p) + 1) {
        if (!textEditor_->enFila(p)) inicios.push_back(p);   // las filas de tabla no son listas
        if (buffer_->line_end(p) >= buffer_->length()) break;
    }
    if (inicios.empty()) return;
    bool todas = true;
    for (int p : inicios) {
        int n = 0;
        if (!prefijoEn(p, &n) || (n != 0) != numerada) todas = false;
    }
    // la numeracion sigue la de una lista que este justo arriba
    int primero = 1, n = 0;
    if (ini > 0 && prefijoEn(buffer_->line_start(ini - 1), &n) && n) primero = n + 1;
    sinFormato_ = true;
    int cursor = textEditor_->insert_position();
    // de atras hacia adelante, asi las posiciones de las lineas anteriores no cambian
    for (size_t k = inicios.size(); k-- > 0;) {
        int p = inicios[k];
        int viejo = static_cast<int>(prefijoEn(p, nullptr));
        std::string nuevo = todas ? "" : (numerada ? estilo::prefijoNumero(primero + static_cast<int>(k)) : estilo::VINETA);
        char* t = buffer_->text_range(p, p + viejo);
        bool igual = nuevo == t;
        free(t);
        if (igual) continue;
        buffer_->replace(p, p + viejo, nuevo.c_str());
        int dif = static_cast<int>(nuevo.size()) - viejo;
        if (cursor >= p + viejo) cursor += dif;
        else if (cursor > p) cursor = p + static_cast<int>(nuevo.size());
    }
    sinFormato_ = false;
    textEditor_->insert_position(cursor);
    // las listas van en parrafos normales
    if (!todas) ponerTipoParrafo(estilo::NORMAL);
}

// El formato pendiente sigue al caracter de la izquierda del cursor (como en
// cualquier procesador de textos), salvo que el usuario lo acabe de cambiar.
void Editor::cursorMovido() {
    int pos = textEditor_->insert_position();
    if (pos != ultimaPos_) {
        int ref = -1;
        if (pos > 0 && buffer_->byte_at(pos - 1) != '\n') ref = pos - 1;
        else if (pos < buffer_->length() && buffer_->byte_at(pos) != '\n') ref = pos;
        bitsPendientes_ = ref >= 0 ? estilo::bits(estilos_->byte_at(ref)) : 0;
        ultimaPos_ = pos;
    }
    bNegrita_->value((bitsPendientes_ & estilo::NEGRITA) != 0);
    bCursiva_->value((bitsPendientes_ & estilo::CURSIVA) != 0);
    bSubrayado_->value((bitsPendientes_ & estilo::SUBRAYADO) != 0);
    tipoParrafo_->value(tipoDeLinea(pos, -1, -1));
    int formato = formatoDeLinea(pos);
    int alin = estilo::alineacionDe(formato);
    for (int a = 0; a < 4; a++) bAlinear_[a]->value(a == alin);
    interlineado_->value(estilo::interlineadoDe(formato));
    int enTabla = textEditor_->enFila(pos) ? 1 : 0;
    if (enTabla != menuTablaActivo_) {
        menuTablaActivo_ = enTabla;
        for (const char* ruta : itemsTabla_) {
            int i = menu_->find_index(ruta);
            if (i < 0) continue;
            int fl = menu_->mode(i);
            menu_->mode(i, enTabla ? fl & ~FL_MENU_INACTIVE : fl | FL_MENU_INACTIVE);
        }
    }
    textEditor_->ponerFinal(tipoLineaFinal_, formatoFinal_);
    programarEstado();
}

// ---- menu del clic derecho -------------------------------------------------------

namespace {
// En las etiquetas de FLTK "&" subraya la letra siguiente: se escribe "&&".
std::string etiqueta(const std::string& s) {
    std::string r;
    for (char c : s) { r += c; if (c == '&') r += '&'; }
    return r;
}
}  // namespace

// Cortar, copiar, pegar y, sobre una palabra mal escrita, las sugerencias del
// corrector, agregarla al diccionario u omitirla.
void Editor::menuContextual(int x, int y) {
    int pos = textEditor_->insert_position();
    int s0 = 0, s1 = 0;
    bool sel = buffer_->selection_position(&s0, &s1) && s0 != s1;
    int ini = 0, fin = 0;
    std::string palabra;
    bool error = ortografia_->errorEn(sel ? s0 : pos, ini, fin, palabra) && (!sel || (s0 >= ini && s1 <= fin));
    std::vector<std::string> sug;
    if (error) sug = ortografia_->sugerencias(palabra);

    enum { CORTAR = 1, COPIAR, PEGAR, TODO, AGREGAR, OMITIR,
           FILA_ARRIBA, FILA_ABAJO, COL_IZQ, COL_DER, BORRAR_FILA, BORRAR_COL, SUGERENCIA = 100 };
    std::vector<std::string> textos;   // las etiquetas viven hasta que se cierra el menu
    textos.reserve(sug.size() + 1);
    std::vector<Fl_Menu_Item> m;
    auto item = [&](const char* t, long id, int atajo, int flags) {
        Fl_Menu_Item it{};
        it.text = t;
        it.shortcut_ = atajo;
        it.user_data_ = reinterpret_cast<void*>(id);
        it.flags = flags;
        m.push_back(it);
    };
    if (error) {
        for (size_t i = 0; i < sug.size(); i++) {
            textos.push_back(etiqueta(sug[i]));
            item(textos.back().c_str(), SUGERENCIA + static_cast<long>(i), 0, i + 1 == sug.size() ? FL_MENU_DIVIDER : 0);
            m.back().labelfont_ = FL_HELVETICA_BOLD;
        }
        if (sug.empty()) item("(sin sugerencias)", 0, 0, FL_MENU_INACTIVE | FL_MENU_DIVIDER);
        textos.push_back("Agregar \xC2\xAB" + etiqueta(palabra) + "\xC2\xBB al diccionario");
        item(textos.back().c_str(), AGREGAR, 0, 0);
        item("Omitir todas", OMITIR, 0, FL_MENU_DIVIDER);
    }
    if (textEditor_->enFila(pos)) {
        item("Insertar fila arriba", FILA_ARRIBA, 0, 0);
        item("Insertar fila abajo", FILA_ABAJO, 0, 0);
        item("Insertar columna a la izquierda", COL_IZQ, 0, 0);
        item("Insertar columna a la derecha", COL_DER, 0, 0);
        item("Eliminar fila", BORRAR_FILA, 0, 0);
        item("Eliminar columna", BORRAR_COL, 0, FL_MENU_DIVIDER);
    }
    item("Cortar", CORTAR, FL_COMMAND + 'x', sel ? 0 : FL_MENU_INACTIVE);
    item("Copiar", COPIAR, FL_COMMAND + 'c', sel ? 0 : FL_MENU_INACTIVE);
    item("Pegar", PEGAR, FL_COMMAND + 'v', FL_MENU_DIVIDER);
    item("Seleccionar todo", TODO, FL_COMMAND + 'a', 0);
    m.push_back(Fl_Menu_Item{});   // fin de la lista

    const Fl_Menu_Item* r = m[0].popup(x, y);
    if (!r) return;
    long id = reinterpret_cast<long>(r->user_data_);
    switch (id) {
        case CORTAR: textEditor_->cortar(); break;
        case COPIAR: textEditor_->copiar(); break;
        case PEGAR: textEditor_->pegar(); break;
        case TODO: textEditor_->seleccionarTodo(); break;
        case AGREGAR: ortografia_->agregar(palabra, true); break;
        case OMITIR: ortografia_->agregar(palabra, false); break;
        case FILA_ARRIBA: insertarFila(false); break;
        case FILA_ABAJO: insertarFila(true); break;
        case COL_IZQ: insertarColumna(false); break;
        case COL_DER: insertarColumna(true); break;
        case BORRAR_FILA: eliminarFila(); break;
        case BORRAR_COL: eliminarColumna(); break;
        default:
            if (id >= SUGERENCIA && id - SUGERENCIA < static_cast<long>(sug.size())) {
                const std::string& s = sug[id - SUGERENCIA];
                reemplazarPalabra(ini, fin, s);
                textEditor_->insert_position(ini + static_cast<int>(s.size()));
            }
    }
    textEditor_->take_focus();
}

// La palabra nueva con el formato de la vieja (negrita, cursiva...), con historial.
void Editor::reemplazarPalabra(int ini, int fin, const std::string& nuevo) {
    bitsPendientes_ = estilo::bits(estilos_->byte_at(ini));
    buffer_->replace(ini, fin, nuevo.c_str());
    ultimaPos_ = -1;   // que el formato pendiente se vuelva a leer donde quede el cursor
}

// ---- impresion -------------------------------------------------------------------

void Editor::imprimir() {
    std::string error;
    if (!impresion::imprimir(documento(), FUENTES[fuente_].fuente, error) && !error.empty())
        fl_alert("No se pudo imprimir:\n%s", error.c_str());
}

void Editor::exportarPdf() {
    std::string sugerido = gestor_->ruta().empty() ? "documento.pdf" : archivo::cambiarExtension(gestor_->ruta(), "pdf");
    std::string error;
    if (!impresion::exportarPdf(documento(), FUENTES[fuente_].fuente, sugerido, error) && !error.empty())
        fl_alert("No se pudo exportar:\n%s", error.c_str());
}

// ---- estado ------------------------------------------------------------------------

// La barra de estado se actualiza un momento despues del ultimo cambio: contar
// palabras recorre todo el texto y no queremos hacerlo en cada tecla.
void Editor::programarEstado() {
    Fl::remove_timeout(cb_estado, this);
    Fl::add_timeout(contarPalabras_ ? 0.4 : 0.05, cb_estado, this);
}

void Editor::cb_estado(void* v) { static_cast<Editor*>(v)->actualizarEstado(); }

void Editor::actualizarEstado() {
    int pos = textEditor_->insert_position();
    int linea = buffer_->count_lines(0, pos) + 1;
    int col = buffer_->count_displayed_characters(buffer_->line_start(pos), pos) + 1;
    if (contarPalabras_) {
        palabras_ = 0;
        bool dentro = false;
        int n = buffer_->length();
        for (int i = 0; i < n; i++) {
            unsigned char c = static_cast<unsigned char>(buffer_->byte_at(i));
            bool letra = !(c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == estilo::CELDA);
            if (letra && !dentro) palabras_++;
            dentro = letra;
        }
        contarPalabras_ = false;
    }
    textoEstado_ = "  Línea " + std::to_string(linea) + ", columna " + std::to_string(col) +
                   "    |    " + std::to_string(palabras_) + (palabras_ == 1 ? " palabra" : " palabras") +
                   "    |    " + std::to_string(tamano_) + " pt";
    estado_->label(textoEstado_.c_str());
}
