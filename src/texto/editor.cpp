#include "editor.h"
#include <FL/Fl.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Button.H>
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

int AreaTexto::handle(int e) {
    if (e == FL_PASTE && Fl::event_text()) {
        // una tabla de la hoja de calculo se pega con las columnas alineadas
        static std::string tabla;
        if (tablaComoTexto(Fl::event_text(), tabla)) {
            Fl::e_text = const_cast<char*>(tabla.c_str());
            Fl::e_length = static_cast<int>(tabla.size());
        }
    }
    if (e == FL_MOUSEWHEEL && (Fl::event_state() & FL_CTRL)) {
        if (alZoom) alZoom(Fl::event_dy() < 0 ? 1 : -1);
        return 1;
    }
    int r = Fl_Text_Editor::handle(e);
    if ((e == FL_KEYBOARD || e == FL_PUSH || e == FL_DRAG || e == FL_RELEASE) && alMoverCursor) alMoverCursor();
    return r;
}

Editor::Editor(int w, int h, const char* titulo)
    : cargando_(false), sinFormato_(false), bitsPendientes_(0), contarPalabras_(true), palabras_(0) {
    window_ = new Fl_Window(w, h);
    menu_ = new Fl_Menu_Bar(0, 0, w, ALTO_MENU);
    crearBarra(w);

    buffer_ = new Fl_Text_Buffer();
    estilos_ = new Fl_Text_Buffer();
    buffer_->add_modify_callback(cb_modificado, this);
    textEditor_ = new AreaTexto(0, ARRIBA, w, h - ARRIBA - ALTO_ESTADO);
    textEditor_->buffer(buffer_);
    textEditor_->color(FL_WHITE);          // la hoja siempre blanca, aunque haya alto contraste
    textEditor_->cursor_color(FL_BLACK);
    textEditor_->alMoverCursor = [this]() { cursorMovido(); };
    textEditor_->alZoom = [this](int d) { cambiarTamano(d); };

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
            ponerDocumento(formatos::deMarkdown(datos));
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
            DocTexto d;
            d.ponerTextoPlano(datos);
            ponerDocumento(d);
            return true;
        },
        [this, errEscritura](const std::string& ruta, std::string& err) {
            if (archivo::escribir(ruta, documento().texto)) return true;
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
    ortografia_.reset();
    buscar_.reset();
    delete window_;   // destruye menu_ y textEditor_ (el editor se desengancha de los buffers)
    delete buffer_;   // los buffers son nuestros: Fl_Text_Editor no los libera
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
    barra_->box(FL_FLAT_BOX);
    int x = 4, y = ALTO_MENU + 3, h = ALTO_BARRA - 6;
    tipoParrafo_ = new Fl_Choice(x, y, 110, h);
    tipoParrafo_->add("Normal|Título 1|Título 2|Título 3");
    tipoParrafo_->value(0);
    tipoParrafo_->tooltip("Tipo de párrafo (Ctrl+0 a Ctrl+3 con Alt)");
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
        b->argument(bit);
        b->callback([](Fl_Widget* wd, void* v) {
            Editor* e = deMenu(v);
            e->alternarBits(static_cast<int>(wd->argument()));
            e->textEditor_->take_focus();
        }, this);
        x += h + 6;
    };
    boton(bNegrita_, "N", FL_HELVETICA_BOLD, "Negrita (Ctrl+B)", estilo::NEGRITA);
    boton(bCursiva_, "C", FL_HELVETICA_ITALIC, "Cursiva (Ctrl+I)", estilo::CURSIVA);
    boton(bSubrayado_, "S", FL_HELVETICA, "Subrayado (Ctrl+U)", estilo::SUBRAYADO);
    x += 6;
    Fl_Button* lista = new Fl_Button(x, y, 70, h, "\xE2\x80\xA2 Lista");
    lista->tooltip("Lista con viñetas (Ctrl+L)");
    lista->clear_visible_focus();
    lista->callback([](Fl_Widget*, void* v) { deMenu(v)->alternarLista(); deMenu(v)->textEditor_->take_focus(); }, this);

    Fl_Box* resto = new Fl_Box(x + 76, y, 1, h);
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

    menu_->add("Formato/Negrita", FL_COMMAND + 'b', [](Fl_Widget*, void* v) { deMenu(v)->alternarBits(estilo::NEGRITA); }, this);
    menu_->add("Formato/Cursiva", FL_COMMAND + 'i', [](Fl_Widget*, void* v) { deMenu(v)->alternarBits(estilo::CURSIVA); }, this);
    menu_->add("Formato/Subrayado", FL_COMMAND + 'u', [](Fl_Widget*, void* v) { deMenu(v)->alternarBits(estilo::SUBRAYADO); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Formato/Párrafo normal", FL_ALT + '0', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::NORMAL); }, this);
    menu_->add("Formato/Título 1", FL_ALT + '1', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::TITULO1); }, this);
    menu_->add("Formato/Título 2", FL_ALT + '2', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::TITULO2); }, this);
    menu_->add("Formato/Título 3", FL_ALT + '3', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoParrafo(estilo::TITULO3); }, this,
               FL_MENU_DIVIDER);
    menu_->add("Formato/Lista con viñetas", FL_COMMAND + 'l', [](Fl_Widget*, void* v) { deMenu(v)->alternarLista(); }, this);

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
        if (on) { e->estado_->show(); e->textEditor_->resize(0, ARRIBA, W, H - ARRIBA - ALTO_ESTADO); }
        else { e->estado_->hide(); e->textEditor_->resize(0, ARRIBA, W, H - ARRIBA); }
        e->window_->redraw();
        Config::global().ponerEntero("texto.estado", on);
    }, this, FL_MENU_TOGGLE | (c.entero("texto.estado", 1) ? FL_MENU_VALUE : 0));
    if (!c.entero("texto.estado", 1)) {
        estado_->hide();
        textEditor_->size(textEditor_->w(), textEditor_->h() + ALTO_ESTADO);
    }

    menu_->add("Herramientas/Revisar ortografía", FL_F + 7, [](Fl_Widget* w, void* v) {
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
        Fl_Text_Display::Style_Table_Entry& e = tabla_[i];
        e.font = base + b;
        // Fl_Text_Display usa un mismo alto de linea para todo el texto: titulos
        // apenas mas grandes para no separar demasiado las lineas normales.
        static const int extra[] = {0, 6, 3, 1};
        e.size = tamano_ + extra[tipo];
        e.color = (tipo == estilo::TITULO1 || tipo == estilo::TITULO2) ? fl_rgb_color(20, 50, 110) : FL_BLACK;
        e.attr = (bits & estilo::SUBRAYADO) ? Fl_Text_Display::ATTR_UNDERLINE
               : (estilo::ortografia(c) ? Fl_Text_Display::ATTR_SPELLING : 0);
        e.bgcolor = FL_WHITE;
    }
    textEditor_->highlight_data(estilos_, tabla_, estilo::CANT_ESTILOS, 0, nullptr, nullptr);
    textEditor_->textfont(base);
    textEditor_->textsize(tamano_);
    textEditor_->linenumber_size(tamano_ - 2 > 8 ? tamano_ - 2 : 8);
    textEditor_->redraw();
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
    return d;
}

void Editor::ponerDocumento(const DocTexto& d) {
    cargando_ = true;
    estilos_->text(d.estilos.c_str());
    buffer_->text(d.texto.c_str());
    cargando_ = false;
    textEditor_->insert_position(0);
    bitsPendientes_ = 0;
    tipoLineaFinal_ = 0;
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

void Editor::normalizarLinea(int pos) {
    int ini = buffer_->line_start(pos), fin = buffer_->line_end(pos);
    int tipo = ini < fin ? estilo::parrafo(estilos_->byte_at(ini)) : estilo::NORMAL;
    std::string nuevo;
    bool cambio = false;
    int hasta = fin < buffer_->length() ? fin + 1 : fin;   // incluye el salto de linea
    for (int i = ini; i < hasta; i++) {
        char c = estilos_->byte_at(i);
        char n = (i == fin) ? estilo::codigo(tipo, 0) : estilo::conParrafo(c, tipo);
        if (n != c) cambio = true;
        nuevo += n;
    }
    if (cambio) {
        estilos_->replace(ini, hasta, nuevo.c_str());
        textEditor_->redisplay_range(ini, hasta);
    }
}

void Editor::cb_modificado(int pos, int nInserted, int nDeleted, int, const char*, void* v) {
    Editor* e = static_cast<Editor*>(v);
    if (!nInserted && !nDeleted) return;
    e->contarPalabras_ = true;
    e->programarEstado();
    if (e->cargando_) return;

    // Mantener el buffer de estilos del mismo largo que el texto.
    if (nDeleted) {
        e->estilos_->remove(pos, pos + nDeleted);
        e->normalizarLinea(pos);   // si se borro un salto de linea, se unieron dos parrafos
    }
    if (nInserted) {
        int tipo = e->tipoDeLinea(pos, pos, pos + nInserted);
        int bits = e->sinFormato_ ? 0 : e->bitsPendientes_;
        std::string s;
        s.reserve(nInserted);
        for (int i = 0; i < nInserted; i++)
            s += e->buffer_->byte_at(pos + i) == '\n' ? estilo::codigo(tipo, 0) : estilo::codigo(tipo, bits);
        e->estilos_->insert(pos, s.c_str());
        // Enter al final de un titulo: la linea nueva es un parrafo normal.
        if (nInserted == 1 && e->buffer_->byte_at(pos) == '\n' && tipo != estilo::NORMAL) {
            int sig = pos + 1;
            if (sig >= e->buffer_->length()) e->tipoLineaFinal_ = estilo::NORMAL;
            else if (e->buffer_->byte_at(sig) == '\n') e->estilos_->replace(sig, sig + 1, std::string(1, estilo::codigo(estilo::NORMAL, 0)).c_str());
        }
    }
    e->ortografia_->cambio(pos, nInserted);
    if (e->gestor_) e->gestor_->marcarModificado();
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
    estilos_->replace(ini, fin, nuevo.c_str());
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
    for (int i = ini; i < hasta; i++) nuevo += estilo::conParrafo(estilos_->byte_at(i), tipo);
    estilos_->replace(ini, hasta, nuevo.c_str());
    textEditor_->redisplay_range(ini, hasta);
    gestor_->marcarModificado();
    cursorMovido();
}

void Editor::alternarLista() {
    int ini, fin;
    rangoDeLineas(ini, fin);
    // Si todas las lineas ya son lista, se quita la viñeta; si no, se pone en las que falte.
    std::vector<int> inicios;
    for (int p = ini; p <= fin; p = buffer_->line_end(p) + 1) {
        inicios.push_back(p);
        if (buffer_->line_end(p) >= buffer_->length()) break;
    }
    auto esLista = [&](int p) {
        char* t = buffer_->text_range(p, std::min(p + estilo::LARGO_VINETA, buffer_->length()));
        bool r = std::strcmp(t, estilo::VINETA) == 0;
        free(t);
        return r;
    };
    bool todas = true;
    for (int p : inicios) if (!esLista(p)) todas = false;
    sinFormato_ = true;
    int cursor = textEditor_->insert_position();
    // de atras hacia adelante, asi las posiciones de las lineas anteriores no cambian
    for (auto it = inicios.rbegin(); it != inicios.rend(); ++it) {
        if (todas) buffer_->remove(*it, *it + estilo::LARGO_VINETA);
        else if (!esLista(*it)) {
            buffer_->insert(*it, estilo::VINETA);
            if (cursor >= *it) cursor += estilo::LARGO_VINETA;
        }
        else continue;
        if (todas && cursor > *it) cursor = std::max(*it, cursor - estilo::LARGO_VINETA);
    }
    sinFormato_ = false;
    textEditor_->insert_position(cursor);
    // las viñetas van en parrafos normales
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
    programarEstado();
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
