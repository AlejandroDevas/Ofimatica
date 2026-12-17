#include "editor.h"
#include <FL/Fl.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/fl_ask.H>
#include <cctype>
#include <cstdlib>
#include "archivo.h"
#include "config.h"

namespace {
const int ALTO_MENU = 25;
const int ALTO_ESTADO = 20;
const int TAMANO_NORMAL = 14;

struct OpcionFuente { const char* nombre; Fl_Font fuente; };
const OpcionFuente FUENTES[] = {
    {"Sans", FL_HELVETICA}, {"Serif", FL_TIMES}, {"Monoespaciada", FL_COURIER},
};
}

int AreaTexto::handle(int e) {
    if (e == FL_MOUSEWHEEL && (Fl::event_state() & FL_CTRL)) {
        if (alZoom) alZoom(Fl::event_dy() < 0 ? 1 : -1);
        return 1;
    }
    int r = Fl_Text_Editor::handle(e);
    if ((e == FL_KEYBOARD || e == FL_PUSH || e == FL_DRAG || e == FL_RELEASE) && alMoverCursor) alMoverCursor();
    return r;
}

Editor::Editor(int w, int h, const char* titulo)
    : cargando_(false), contarPalabras_(true), palabras_(0) {
    window_ = new Fl_Window(w, h);
    menu_ = new Fl_Menu_Bar(0, 0, w, ALTO_MENU);

    buffer_ = new Fl_Text_Buffer();
    buffer_->add_modify_callback(cb_modificado, this);
    textEditor_ = new AreaTexto(0, ALTO_MENU, w, h - ALTO_MENU - ALTO_ESTADO);
    textEditor_->buffer(buffer_);
    textEditor_->alMoverCursor = [this]() { programarEstado(); };
    textEditor_->alZoom = [this](int d) { cambiarTamano(d); };

    estado_ = new Fl_Box(0, h - ALTO_ESTADO, w, ALTO_ESTADO);
    estado_->box(FL_THIN_UP_BOX);
    estado_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    estado_->labelsize(12);

    window_->resizable(textEditor_);
    window_->end();

    std::vector<Formato> formatos;
    formatos.push_back({"Texto plano", "txt",
        [this](const std::string& ruta, std::string& err) {
            std::string datos;
            if (!archivo::leer(ruta, datos)) { err = "No se pudo leer el archivo."; return false; }
            ponerTexto(datos);
            return true;
        },
        [this](const std::string& ruta, std::string& err) {
            if (!archivo::escribir(ruta, sacarTexto())) { err = "No se pudo escribir (¿disco lleno o sin permiso?)."; return false; }
            return true;
        }});
    // Cualquier otra extension de texto se abre y guarda igual que .txt.
    for (const char* ext : {"md", "csv", "log", "ini", "conf", "c", "cpp", "h", "py", "sh", "html", "xml", "json"}) {
        Formato f = formatos[0];
        f.descripcion = std::string("Texto .") + ext;
        f.ext = ext;
        formatos.push_back(f);
    }
    gestor_.reset(new GestorArchivo(window_, titulo, "texto", formatos, [this]() { ponerTexto(""); }));

    buscar_.reset(new DialogoBuscar(textEditor_));
    crearMenus();

    Config& c = Config::global();
    fuente_ = c.entero("texto.fuente", 0);
    if (fuente_ < 0 || fuente_ > 2) fuente_ = 0;
    tamano_ = c.entero("texto.tamano", TAMANO_NORMAL);
    if (c.entero("texto.ajuste", 1)) textEditor_->wrap_mode(Fl_Text_Display::WRAP_AT_BOUNDS, 0);
    if (c.entero("texto.numeros", 0)) textEditor_->linenumber_width(45);
    aplicarFuente();
    actualizarEstado();
}

Editor::~Editor() {
    Fl::remove_timeout(cb_estado, this);
    buffer_->remove_modify_callback(cb_modificado, this);
    buscar_.reset();
    delete window_;   // destruye menu_ y textEditor_ (el editor se desengancha del buffer)
    delete buffer_;   // el buffer es nuestro: Fl_Text_Editor no lo libera
}

void Editor::mostrar(int argc, char** argv) {
    window_->show(argc, argv);
    textEditor_->take_focus();
}

// ---- menus -----------------------------------------------------------------

namespace {
Editor* deMenu(void* v) { return static_cast<Editor*>(v); }
}

void Editor::crearMenus() {
    gestor_->agregarMenuArchivo(menu_);
    gestor_->agregarSalir(menu_);

    // Las acciones de edicion son las del propio Fl_Text_Editor (kf_*), asi el menu
    // y las teclas hacen exactamente lo mismo.
    menu_->add("Editar/Deshacer", FL_COMMAND + 'z',
               [](Fl_Widget*, void* v) { Fl_Text_Editor::kf_undo(0, static_cast<Fl_Text_Editor*>(v)); }, textEditor_);
    menu_->add("Editar/Rehacer", FL_COMMAND + FL_SHIFT + 'z',
               [](Fl_Widget*, void* v) { Fl_Text_Editor::kf_redo(0, static_cast<Fl_Text_Editor*>(v)); }, textEditor_,
               FL_MENU_DIVIDER);
    menu_->add("Editar/Cortar", FL_COMMAND + 'x',
               [](Fl_Widget*, void* v) { Fl_Text_Editor::kf_cut(0, static_cast<Fl_Text_Editor*>(v)); }, textEditor_);
    menu_->add("Editar/Copiar", FL_COMMAND + 'c',
               [](Fl_Widget*, void* v) { Fl_Text_Editor::kf_copy(0, static_cast<Fl_Text_Editor*>(v)); }, textEditor_);
    menu_->add("Editar/Pegar", FL_COMMAND + 'v',
               [](Fl_Widget*, void* v) { Fl_Text_Editor::kf_paste(0, static_cast<Fl_Text_Editor*>(v)); }, textEditor_);
    menu_->add("Editar/Seleccionar todo", FL_COMMAND + 'a',
               [](Fl_Widget*, void* v) { Fl_Text_Editor::kf_select_all(0, static_cast<Fl_Text_Editor*>(v)); }, textEditor_,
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
    menu_->add("Ver/Ajustar líneas a la ventana", 0, [](Fl_Widget* w, void* v) {
        Editor* e = deMenu(v);
        bool on = static_cast<Fl_Menu_Bar*>(w)->mvalue()->value() != 0;
        e->textEditor_->wrap_mode(on ? Fl_Text_Display::WRAP_AT_BOUNDS : Fl_Text_Display::WRAP_NONE, 0);
        Config::global().ponerEntero("texto.ajuste", on);
    }, this, FL_MENU_TOGGLE | (c.entero("texto.ajuste", 1) ? FL_MENU_VALUE : 0));
    menu_->add("Ver/Números de línea", 0, [](Fl_Widget* w, void* v) {
        Editor* e = deMenu(v);
        bool on = static_cast<Fl_Menu_Bar*>(w)->mvalue()->value() != 0;
        e->textEditor_->linenumber_width(on ? 45 : 0);
        e->textEditor_->redraw();
        Config::global().ponerEntero("texto.numeros", on);
    }, this, FL_MENU_TOGGLE | (c.entero("texto.numeros", 0) ? FL_MENU_VALUE : 0));
    menu_->add("Ver/Barra de estado", 0, [](Fl_Widget* w, void* v) {
        Editor* e = deMenu(v);
        bool on = static_cast<Fl_Menu_Bar*>(w)->mvalue()->value() != 0;
        int W = e->window_->w(), H = e->window_->h();
        if (on) { e->estado_->show(); e->textEditor_->resize(0, ALTO_MENU, W, H - ALTO_MENU - ALTO_ESTADO); }
        else { e->estado_->hide(); e->textEditor_->resize(0, ALTO_MENU, W, H - ALTO_MENU); }
        e->window_->redraw();
        Config::global().ponerEntero("texto.estado", on);
    }, this, FL_MENU_TOGGLE | (c.entero("texto.estado", 1) ? FL_MENU_VALUE : 0));
    if (!c.entero("texto.estado", 1)) {
        estado_->hide();
        textEditor_->size(textEditor_->w(), textEditor_->h() + ALTO_ESTADO);
    }
}

void Editor::aplicarFuente() {
    if (tamano_ < 8) tamano_ = 8;
    if (tamano_ > 48) tamano_ = 48;
    textEditor_->textfont(FUENTES[fuente_].fuente);
    textEditor_->textsize(tamano_);
    textEditor_->linenumber_size(tamano_ - 2 > 8 ? tamano_ - 2 : 8);
    textEditor_->redraw();
}

void Editor::cambiarTamano(int delta) {
    tamano_ = delta == 0 ? TAMANO_NORMAL : tamano_ + delta;
    aplicarFuente();
    Config::global().ponerEntero("texto.tamano", tamano_);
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
    programarEstado();
}

// ---- texto y estado ---------------------------------------------------------

void Editor::ponerTexto(const std::string& s) {
    cargando_ = true;
    buffer_->text(s.c_str());
    cargando_ = false;
    textEditor_->insert_position(0);
    contarPalabras_ = true;
    programarEstado();
}

std::string Editor::sacarTexto() const {
    char* t = buffer_->text();   // copia nueva: hay que liberarla
    std::string s(t);
    free(t);
    return s;
}

void Editor::cb_modificado(int, int nInserted, int nDeleted, int, const char*, void* v) {
    Editor* e = static_cast<Editor*>(v);
    if (!nInserted && !nDeleted) return;
    e->contarPalabras_ = true;
    e->programarEstado();
    if (e->cargando_ || !e->gestor_) return;
    e->gestor_->marcarModificado();
}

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
            bool letra = !(c == ' ' || c == '\n' || c == '\t' || c == '\r');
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
