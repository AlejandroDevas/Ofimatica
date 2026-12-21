#include "calculo.h"
#include <cmath>
#include <cstring>
#include <FL/Fl.H>
#include <FL/Fl_Color_Chooser.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Menu_Item.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Spinner.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include "archivo.h"
#include "estilo.h"
#include "formatos_calc.h"
#include "grafico.h"
#include "impresion_calc.h"
#include <cstdlib>
#include <algorithm>
#include <utility>
#include <functional>

namespace {
const int ALTO_BARRA = 25;
const int ALTO_PIE = 24;
const size_t MAX_DESHACER = 200;
// Tope de memoria de deshacer + rehacer. Un paso que guarda el libro entero ocupa
// ~90 bytes por celda (medido en la ASUS: 4.4 MB con 50 000 celdas); sin tope, 200
// pasos llegaban a 1.7 GB en un equipo de 2 GB.
const size_t MAX_BYTES_DESHACER = 64u << 20;

size_t bytesCeldas(const std::vector<Libro::CeldaGuardada>& v) {
    size_t b = v.capacity() * sizeof(Libro::CeldaGuardada);
    for (const Libro::CeldaGuardada& c : v)
        if (c.crudo.capacity() > 15) b += c.crudo.capacity();   // los cortos van dentro del string
    return b;
}
size_t bytesInstantanea(const std::shared_ptr<Libro::Instantanea>& i) {
    if (!i) return 0;
    size_t b = sizeof(Libro::Instantanea);
    for (const auto& h : i->hojas)
        b += sizeof(h) + bytesCeldas(h.celdas) + h.anchos.size() * 48 + h.combinadas.capacity() * sizeof(Libro::Combinada);
    return b;
}
Calculo* deMenu(void* v) { return static_cast<Calculo*>(v); }
}

int EntradaFormula::handle(int e) {
    if (e == FL_KEYBOARD) {
        int dentro = Fl::event_state(FL_CTRL | FL_ALT | FL_META);
        if (!dentro) {
            switch (Fl::event_key()) {
                case FL_Enter:
                case FL_KP_Enter: if (alConfirmar) alConfirmar(1, 0); return 1;
                case FL_Down:     if (alConfirmar) alConfirmar(1, 0); return 1;
                case FL_Up:       if (alConfirmar) alConfirmar(-1, 0); return 1;
                case FL_Tab:      if (alConfirmar) alConfirmar(0, (Fl::event_state() & FL_SHIFT) ? -1 : 1); return 1;
                case FL_Escape:   if (alCancelar) alCancelar(); return 1;
            }
        }
    }
    return Fl_Input::handle(e);
}

bool Calculo::cargarEn(const std::string& ruta, Libro& libro, std::string& error) {
    std::string ext = archivo::extension(ruta), aviso;
    if (ext == "ods" || ext == "ots") return formatos::abrirOds(ruta, libro, error, aviso);
    if (ext == "xlsx") return formatos::abrirXlsx(ruta, libro, error, aviso);
    std::string csv;
    if (!archivo::leer(ruta, csv)) { error = "No se pudo leer el archivo."; return false; }
    libro.vaciar();
    libro.deCsv(0, csv);
    return true;
}

Calculo::Calculo(int w, int h, const char* titulo) {
    libro_.regional = Regional::delSistema();
    window_ = new Fl_Window(w, h);

    menu_ = new Fl_Menu_Bar(0, 0, w, ALTO_BARRA);

    etiquetaCelda_ = new Fl_Box(0, ALTO_BARRA, 70, ALTO_BARRA, "A1");
    etiquetaCelda_->box(FL_THIN_DOWN_BOX);
    etiquetaCelda_->labelfont(FL_HELVETICA_BOLD);

    entrada_ = new EntradaFormula(70, ALTO_BARRA, w - 70, ALTO_BARRA);
    entrada_->when(FL_WHEN_CHANGED);
    entrada_->callback(cb_cambio, this);

    tabla_ = new VistaTabla(0, 2 * ALTO_BARRA, w, h - 2 * ALTO_BARRA - ALTO_PIE, &libro_);

    int yPie = h - ALTO_PIE;
    pestanas_ = new Fl_Group(0, yPie, w / 2, ALTO_PIE);
    pestanas_->user_data(this);   // para cb_pestana
    pestanas_->end();
    estado_ = new Fl_Box(w / 2, yPie, w - w / 2, ALTO_PIE);
    estado_->box(FL_THIN_DOWN_BOX);
    estado_->align(FL_ALIGN_RIGHT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    estado_->labelsize(12);

    window_->resizable(tabla_);
    window_->end();

    auto aviso = [](std::string& err, const std::string& a) { if (!a.empty()) err = a; };
    auto cargarOds = [this, aviso](const std::string& ruta, std::string& err) {
        std::string a;
        if (!formatos::abrirOds(ruta, libro_, err, a)) return false;
        documentoNuevo();
        aviso(err, a);
        return true;
    };
    auto guardarOds = [this](const std::string& ruta, std::string& err) { return formatos::guardarOds(libro_, ruta, err); };
    auto cargarXlsx = [this, aviso](const std::string& ruta, std::string& err) {
        std::string a;
        if (!formatos::abrirXlsx(ruta, libro_, err, a)) return false;
        documentoNuevo();
        aviso(err, a);
        return true;
    };
    auto cargarCsv = [this](const std::string& ruta, std::string& err) {
        std::string bytes;
        if (!archivo::leer(ruta, bytes)) { err = "No se pudo leer el archivo."; return false; }
        utf8::Codificacion cod;
        std::string csv = utf8::deArchivo(bytes, cod);
        bool crlf = csv.find("\r\n") != std::string::npos;
        libro_.vaciar();
        int perdidas = libro_.deCsv(0, csv);
        documentoNuevo();
        codificacionCsv_ = cod;
        crlfCsv_ = crlf;
        if (perdidas > 0)
            err = "Este archivo es más grande que la hoja. " + std::to_string(perdidas) +
                  " celdas con datos no caben y se perderán si guardas.";
        return true;
    };
    auto guardarCsv = [this](const std::string& ruta, std::string& err) {
        // con coma decimal, el separador es punto y coma (como lo espera LibreOffice en esa region)
        std::string t = libro_.aCsv(hoja(), libro_.regional.comaDecimal ? ';' : ',');
        if (crlfCsv_) t = utf8::aSaltosWindows(t);
        bool perdido;
        std::string bytes = utf8::aArchivo(t, codificacionCsv_, perdido);
        if (perdido) {   // algo no entra en Latin-1: mejor UTF-8 (con BOM, para Excel) que perderlo
            codificacionCsv_ = utf8::UTF8_BOM;
            bytes = utf8::aArchivo(t, codificacionCsv_, perdido);
        }
        if (!archivo::escribir(ruta, bytes)) {
            err = "No se pudo escribir (¿disco lleno o sin permiso?).";
            return false;
        }
        return true;
    };
    std::vector<FormatoArchivo> formatos = {
        {"Hoja de cálculo ODF", "ods", cargarOds, guardarOds},
        {"Valores separados por comas (solo la hoja actual)", "csv", cargarCsv, guardarCsv, true},
        {"Libro de Excel", "xlsx", cargarXlsx, nullptr},
    };
    gestor_.reset(new GestorArchivo(window_, titulo, "calc", formatos, [this]() {
        libro_.vaciar();
        documentoNuevo();
    }));
    // guardar: primero se confirma lo que haya a medio escribir en la barra
    gestor_->antesDeGuardar([this]() { confirmarEdicion(); });
    construirMenu();

    tabla_->alMover    = [this](int f, int c, bool ext) { irA(f, c, ext); };
    tabla_->alEditar   = [this]() { empezarEdicion(true); };
    tabla_->alEscribir = [this]() { empezarEdicion(false); };
    tabla_->alBorrar   = [this]() { borrarSeleccion(); };
    tabla_->alRellenar = [this](int f, int c) { rellenar(f, c); };
    tabla_->alPegar    = [this](const char* t) { pegar(t); };
    tabla_->alCambiarAncho = [this]() { gestor_->marcarModificado(); };
    tabla_->alMenuContextual = [this](int x, int y) { menuContextual(x, y); };
    entrada_->alConfirmar = [this](int df, int dc) {
        int f, c;
        tabla_->vecina(df, dc, f, c);
        irA(f, c);
        tabla_->take_focus();
    };
    entrada_->alCancelar = [this]() { cancelarEdicion(); };

    reconstruirPestanas();
    actualizarBarra();
}

Calculo::~Calculo() {
    delete window_;   // destruye la tabla antes que libro_ (la tabla lo lee al dibujar)
}

void Calculo::construirMenu() {
    gestor_->agregarMenuArchivo(menu_);
    menu_->add("Archivo/Imprimir...", FL_COMMAND + 'p', [](Fl_Widget*, void* v) { deMenu(v)->imprimir(); }, this);
    menu_->add("Archivo/Exportar a PDF...", 0, [](Fl_Widget*, void* v) { deMenu(v)->exportarPdf(); }, this, FL_MENU_DIVIDER);
    gestor_->agregarSalir(menu_);

    menu_->add("Editar/Deshacer", FL_COMMAND + 'z', [](Fl_Widget*, void* v) { deMenu(v)->deshacer(); }, this);
    menu_->add("Editar/Rehacer", FL_COMMAND + 'y', [](Fl_Widget*, void* v) { deMenu(v)->rehacer(); }, this, FL_MENU_DIVIDER);
    menu_->add("Editar/Rehacer (Ctrl+Shift+Z)", FL_COMMAND + FL_SHIFT + 'z', [](Fl_Widget*, void* v) { deMenu(v)->rehacer(); }, this, FL_MENU_INVISIBLE);   // el otro atajo comun
    menu_->add("Editar/Cortar", FL_COMMAND + 'x', [](Fl_Widget*, void* v) { deMenu(v)->copiar(true); }, this);
    menu_->add("Editar/Copiar", FL_COMMAND + 'c', [](Fl_Widget*, void* v) { deMenu(v)->copiar(false); }, this);
    menu_->add("Editar/Pegar", FL_COMMAND + 'v', [](Fl_Widget*, void* v) {
        Calculo* c = deMenu(v);
        Fl::paste(*c->tabla_, 1);   // llega como FL_PASTE a la tabla
    }, this);
    menu_->add("Editar/Borrar contenido", FL_Delete, [](Fl_Widget*, void* v) { deMenu(v)->borrarSeleccion(); }, this, FL_MENU_DIVIDER);
    menu_->add("Editar/Buscar...", FL_COMMAND + 'f', [](Fl_Widget*, void* v) { deMenu(v)->abrirBuscar(false); }, this);
    menu_->add("Editar/Buscar siguiente", FL_F + 3, [](Fl_Widget*, void* v) { deMenu(v)->buscarSiguiente(false); }, this);
    menu_->add("Editar/Buscar anterior", FL_SHIFT + FL_F + 3, [](Fl_Widget*, void* v) { deMenu(v)->buscarSiguiente(true); }, this);
    menu_->add("Editar/Reemplazar...", FL_COMMAND + 'h', [](Fl_Widget*, void* v) { deMenu(v)->abrirBuscar(true); }, this, FL_MENU_DIVIDER);
    menu_->add("Editar/Rellenar hacia abajo", FL_COMMAND + 'd', [](Fl_Widget*, void* v) { deMenu(v)->rellenarHacia(true); }, this);
    menu_->add("Editar/Rellenar a la derecha", FL_COMMAND + 'r', [](Fl_Widget*, void* v) { deMenu(v)->rellenarHacia(false); }, this, FL_MENU_DIVIDER);
    menu_->add("Editar/Seleccionar todo", FL_COMMAND + 'a', [](Fl_Widget*, void* v) {
        Calculo* c = deMenu(v);
        int uf, uc;
        c->libro_.areaUsada(c->hoja(), uf, uc);
        c->confirmarEdicion();
        c->tabla_->seleccionarRango(0, 0, std::max(uf, 0), std::max(uc, 0));
        c->actualizarBarra();
    }, this);

    menu_->add("Formato/Celdas...", FL_COMMAND + '1', [](Fl_Widget*, void* v) { deMenu(v)->dialogoFormato(); }, this, FL_MENU_DIVIDER);
    menu_->add("Formato/Negrita", FL_COMMAND + 'b', [](Fl_Widget*, void* v) { deMenu(v)->alternarNegrita(); }, this);
    menu_->add("Formato/General", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoFormato(Formato::GENERAL); }, this);
    menu_->add("Formato/Número (1.234,50)", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoFormato(Formato::NUMERO); }, this);
    menu_->add("Formato/Moneda ($)", FL_COMMAND + FL_SHIFT + '4', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoFormato(Formato::MONEDA); }, this);
    menu_->add("Formato/Porcentaje (%)", FL_COMMAND + FL_SHIFT + '5', [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoFormato(Formato::PORCENTAJE); }, this);
    menu_->add("Formato/Fecha", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerTipoFormato(Formato::FECHA); }, this, FL_MENU_DIVIDER);
    menu_->add("Formato/Bordes/Todos", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerBordes(0); }, this);
    menu_->add("Formato/Bordes/Contorno", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerBordes(1); }, this);
    menu_->add("Formato/Bordes/Línea abajo", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerBordes(2); }, this);
    menu_->add("Formato/Bordes/Quitar", 0, [](Fl_Widget*, void* v) { deMenu(v)->ponerBordes(3); }, this, FL_MENU_DIVIDER);
    menu_->add("Formato/Combinar celdas", FL_COMMAND + 'm', [](Fl_Widget*, void* v) { deMenu(v)->combinarCeldas(true); }, this);
    menu_->add("Formato/Separar celdas", FL_COMMAND + FL_SHIFT + 'm', [](Fl_Widget*, void* v) { deMenu(v)->combinarCeldas(false); }, this, FL_MENU_DIVIDER);
    menu_->add("Formato/Ancho de columna...", 0, [](Fl_Widget*, void* v) { deMenu(v)->anchoColumna(); }, this);

    menu_->add("Hoja/Insertar filas", FL_COMMAND + '+', [](Fl_Widget*, void* v) { deMenu(v)->estructura(true, true); }, this);
    menu_->add("Hoja/Eliminar filas", FL_COMMAND + '-', [](Fl_Widget*, void* v) { deMenu(v)->estructura(true, false); }, this);
    menu_->add("Hoja/Insertar columnas", FL_COMMAND + FL_SHIFT + '+', [](Fl_Widget*, void* v) { deMenu(v)->estructura(false, true); }, this);
    menu_->add("Hoja/Eliminar columnas", FL_COMMAND + FL_SHIFT + '-', [](Fl_Widget*, void* v) { deMenu(v)->estructura(false, false); }, this, FL_MENU_DIVIDER);
    menu_->add("Hoja/Fijar primera fila", 0, [](Fl_Widget* w, void* v) {
        Calculo* c = deMenu(v);
        const Fl_Menu_Item* it = static_cast<Fl_Menu_Bar*>(w)->mvalue();
        bool si = it && it->value();
        if (si == c->libro_.filaFija(c->hoja())) return;
        c->libro_.ponerFilaFija(c->hoja(), si);
        c->tabla_->fijarPrimeraFila(si);
        c->gestor_->marcarModificado();
    }, this, FL_MENU_TOGGLE | FL_MENU_DIVIDER);
    menu_->add("Hoja/Nueva hoja", FL_SHIFT + FL_F + 11, [](Fl_Widget*, void* v) { deMenu(v)->nuevaHoja(); }, this);
    menu_->add("Hoja/Renombrar...", 0, [](Fl_Widget*, void* v) { deMenu(v)->renombrarHoja(); }, this);
    menu_->add("Hoja/Eliminar", 0, [](Fl_Widget*, void* v) { deMenu(v)->eliminarHoja(); }, this, FL_MENU_DIVIDER);
    menu_->add("Hoja/Anterior", FL_COMMAND + FL_Page_Up, [](Fl_Widget*, void* v) {
        Calculo* c = deMenu(v);
        if (c->hoja() > 0) c->cambiarHoja(c->hoja() - 1);
    }, this);
    menu_->add("Hoja/Siguiente", FL_COMMAND + FL_Page_Down, [](Fl_Widget*, void* v) {
        Calculo* c = deMenu(v);
        if (c->hoja() + 1 < c->libro_.hojas()) c->cambiarHoja(c->hoja() + 1);
    }, this);

    menu_->add("Datos/Ordenar de menor a mayor", 0, [](Fl_Widget*, void* v) { deMenu(v)->ordenar(true); }, this);
    menu_->add("Datos/Ordenar de mayor a menor", 0, [](Fl_Widget*, void* v) { deMenu(v)->ordenar(false); }, this, FL_MENU_DIVIDER);
    menu_->add("Datos/Gráfico del rango...", FL_F + 11, [](Fl_Widget*, void* v) { deMenu(v)->graficar(); }, this);
}

void Calculo::mostrar() {
    estilo_visual::ajustarVentana(window_);
    window_->show();   // sin argv: los argumentos son archivos, no opciones de FLTK
    tabla_->take_focus();
}

// Lo que escribe el usuario en la barra: desde ese momento hay cambios sin confirmar.
void Calculo::cb_cambio(Fl_Widget*, void* v) {
    Calculo* c = static_cast<Calculo*>(v);
    c->editando_ = true;
    c->gestor_->marcarModificado();
}

void Calculo::documentoNuevo() {
    editando_ = false;
    codificacionCsv_ = utf8::UTF8_BOM;
    crlfCsv_ = false;
    deshacer_.clear();
    rehacer_.clear();
    copiado_ = Copiado();
    tabla_->ponerHoja(0);
    reconstruirPestanas();
    actualizarBarra();
}

void Calculo::irA(int fila, int col, bool extender) {
    confirmarEdicion();   // si habia algo a medio escribir, se queda en la celda de donde sales
    tabla_->seleccionar(fila, col, extender);
    actualizarBarra();
}

void Calculo::confirmarEdicion() {
    if (!editando_) return;
    editando_ = false;
    int f = tabla_->filaSel(), c = tabla_->colSel();
    std::string nuevo = entrada_->value();
    if (nuevo != libro_.crudo(hoja(), f, c)) {
        cambiar(f, c, f, c, [&]() { libro_.poner(hoja(), f, c, nuevo); });
    }
}

void Calculo::cancelarEdicion() {
    editando_ = false;
    actualizarBarra();
    tabla_->take_focus();
}

void Calculo::empezarEdicion(bool conservarTexto) {
    if (!conservarTexto) entrada_->value("");
    entrada_->take_focus();
    entrada_->insert_position(static_cast<int>(std::strlen(entrada_->value())));
}

void Calculo::actualizarBarra() {
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    int f = tabla_->filaSel(), c = tabla_->colSel();
    std::string etiqueta = Libro::nombreCelda(f, c);
    if (tabla_->rangoMultiple()) etiqueta = Libro::nombreCelda(f1, c1) + ":" + Libro::nombreCelda(f2, c2);
    etiquetaCelda_->copy_label(etiqueta.c_str());
    entrada_->value(libro_.crudo(hoja(), f, c).c_str());
    aviso_.clear();
    actualizarEstado();
}

// Barra de estado: error de sintaxis de la formula, o suma y promedio del rango.
void Calculo::actualizarEstado() {
    int f = tabla_->filaSel(), c = tabla_->colSel();
    std::string err = libro_.errorDeFormula(hoja(), f, c);
    if (!err.empty()) textoEstado_ = "Error en la fórmula: " + err + "  ";
    else if (tabla_->rangoMultiple()) {
        int f1, c1, f2, c2;
        tabla_->rango(f1, c1, f2, c2);
        double suma = 0;
        long numeros = 0, llenas = 0;
        for (const Libro::CeldaGuardada& g : libro_.copiarRango(hoja(), f1, c1, f2, c2)) {
            if (g.crudo.empty()) continue;
            llenas++;
            Valor v = libro_.valor(hoja(), g.f, g.c);
            if (v.tipo == Valor::NUMERO) { suma += v.num; numeros++; }
        }
        Formato general;
        textoEstado_ = "Cuenta: " + std::to_string(llenas);
        if (numeros) textoEstado_ += "   Suma: " + libro_.numeroATexto(suma, general) +
                                     "   Promedio: " + libro_.numeroATexto(suma / numeros, general);
        textoEstado_ += "  ";
    } else textoEstado_ = aviso_.empty() ? "" : aviso_ + "  ";
    estado_->label(textoEstado_.c_str());
    estado_->redraw();
}

// ---- hojas --------------------------------------------------------------------------------

// argument() es el numero de hoja; el Calculo esta en el grupo de las pestañas
// (en FLTK argument() y user_data() son el mismo dato).
void Calculo::cb_pestana(Fl_Widget* w, void*) {
    Calculo* c = static_cast<Calculo*>(w->parent()->user_data());
    int h = static_cast<int>(w->argument());
    if (h < 0) { c->nuevaHoja(); return; }
    if (Fl::event_button() == 3 || Fl::event_clicks() > 0) {
        c->cambiarHoja(h);
        c->renombrarHoja();
        return;
    }
    c->cambiarHoja(h);
}

void Calculo::reconstruirPestanas() {
    // la marca de "Fijar primera fila" es de cada hoja
    if (Fl_Menu_Item* it = const_cast<Fl_Menu_Item*>(menu_->find_item("Hoja/Fijar primera fila"))) {
        if (libro_.filaFija(hoja())) it->set(); else it->clear();
    }
    pestanas_->clear();
    pestanas_->begin();
    int x = pestanas_->x() + 2;
    fl_font(FL_HELVETICA, 12);
    for (int h = 0; h < libro_.hojas(); h++) {
        int w = static_cast<int>(fl_width(libro_.nombreHoja(h).c_str())) + 20;
        Fl_Button* b = new Fl_Button(x, pestanas_->y() + 1, w, ALTO_PIE - 2);
        b->copy_label(libro_.nombreHoja(h).c_str());
        b->labelsize(12);
        b->box(h == hoja() ? FL_DOWN_BOX : FL_UP_BOX);
        if (h == hoja()) { b->color(FL_WHITE); b->labelcolor(FL_BLACK); b->labelfont(FL_HELVETICA_BOLD); }
        b->callback(cb_pestana);
        b->argument(h);
        b->tooltip("Doble clic: renombrar");
        b->visible_focus(0);
        x += w;
    }
    Fl_Button* mas = new Fl_Button(x, pestanas_->y() + 1, 24, ALTO_PIE - 2, "+");
    mas->callback(cb_pestana);
    mas->argument(-1);
    mas->tooltip("Nueva hoja");
    mas->visible_focus(0);
    pestanas_->end();
    pestanas_->redraw();
}

void Calculo::cambiarHoja(int h) {
    if (h == hoja()) return;
    confirmarEdicion();
    tabla_->ponerHoja(h);
    reconstruirPestanas();
    actualizarBarra();
    tabla_->take_focus();
}

void Calculo::nuevaHoja() {
    confirmarEdicion();
    int h = -1;
    cambiarTodo(hoja(), [&]() { h = libro_.agregarHoja(); return true; });
    tabla_->ponerHoja(h);
    reconstruirPestanas();
    actualizarBarra();
}

void Calculo::renombrarHoja() {
    const char* r = fl_input("Nombre de la hoja:", libro_.nombreHoja(hoja()).c_str());
    if (!r || libro_.nombreHoja(hoja()) == r) return;
    std::string nombre = r;   // fl_input reutiliza su buffer
    if (!cambiarTodo(hoja(), [&]() { return libro_.renombrarHoja(hoja(), nombre); })) {
        fl_alert("No se puede usar ese nombre: está vacío, ya existe o tiene alguno de estos caracteres: [ ] * ? : / \\ ' !");
        return;
    }
    gestor_->marcarModificado();
    reconstruirPestanas();
    actualizarBarra();   // las formulas que nombraban la hoja cambiaron
    tabla_->redraw();
}

void Calculo::eliminarHoja() {
    if (libro_.hojas() <= 1) { fl_alert("El libro debe tener al menos una hoja."); return; }
    int r = fl_choice("¿Eliminar la hoja «%s»? Se puede deshacer con Ctrl+Z.", "Cancelar", "Eliminar", nullptr,
                      libro_.nombreHoja(hoja()).c_str());
    if (r != 1) return;
    editando_ = false;
    int h = hoja();
    // Paso con el libro entero: los pasos anteriores apuntan a indices de hoja que
    // cambian, pero al deshacer se vuelve primero a este estado y quedan bien.
    cambiarTodo(h, [&]() { return libro_.eliminarHoja(h); });
    tabla_->ponerHoja(std::min(h, libro_.hojas() - 1));
    reconstruirPestanas();
    actualizarBarra();
}

// ---- deshacer ------------------------------------------------------------------------------

void Calculo::cambiar(int f1, int c1, int f2, int c2, const std::function<void()>& fn) {
    Cambio c;
    c.hoja = hoja();
    c.f1 = f1; c.c1 = c1; c.f2 = f2; c.c2 = c2;
    c.antes = libro_.copiarRango(c.hoja, f1, c1, f2, c2);
    fn();
    c.despues = libro_.copiarRango(c.hoja, f1, c1, f2, c2);
    apilar(std::move(c));
    gestor_->marcarModificado();
    tabla_->redraw();
    actualizarEstado();
}

bool Calculo::cambiarTodo(int h, const std::function<bool()>& fn) {
    Cambio c;
    c.hoja = h;
    c.f1 = c.f2 = tabla_->filaSel();
    c.c1 = c.c2 = tabla_->colSel();
    c.todoAntes = std::make_shared<Libro::Instantanea>(libro_.instantanea());
    if (!fn()) return false;
    apilar(std::move(c));
    gestor_->marcarModificado();
    return true;
}

void Calculo::apilar(Cambio c) {
    c.bytes = sizeof(Cambio) + bytesCeldas(c.antes) + bytesCeldas(c.despues) +
              bytesInstantanea(c.todoAntes) + bytesInstantanea(c.todoDespues);
    deshacer_.push_back(std::move(c));
    rehacer_.clear();
    // Se olvidan los pasos mas viejos; el ultimo siempre se puede deshacer.
    size_t total = 0;
    for (const Cambio& x : deshacer_) total += x.bytes;
    size_t quitar = 0;
    while (deshacer_.size() - quitar > 1 &&
           (deshacer_.size() - quitar > MAX_DESHACER || total > MAX_BYTES_DESHACER)) {
        total -= deshacer_[quitar].bytes;
        quitar++;
    }
    if (quitar) deshacer_.erase(deshacer_.begin(), deshacer_.begin() + quitar);
}

void Calculo::aplicar(Cambio& c, bool haciaAtras) {
    editando_ = false;
    if (c.todoAntes) {
        if (haciaAtras) {
            // el libro de ahora es el de despues del cambio: se guarda para rehacer
            c.todoDespues = std::make_shared<Libro::Instantanea>(libro_.instantanea());
            libro_.restaurar(*c.todoAntes);
        } else {
            libro_.restaurar(*c.todoDespues);
            c.todoDespues.reset();   // al volver a deshacer se toma de nuevo
        }
        c.bytes = sizeof(Cambio) + bytesInstantanea(c.todoAntes) + bytesInstantanea(c.todoDespues);
        tabla_->ponerHoja(std::max(0, std::min(c.hoja, libro_.hojas() - 1)));
        tabla_->recargarAnchos();
        reconstruirPestanas();
    } else {
        if (c.hoja != hoja() && c.hoja < libro_.hojas()) { tabla_->ponerHoja(c.hoja); reconstruirPestanas(); }
        libro_.restaurarRango(c.hoja, c.f1, c.c1, c.f2, c.c2, haciaAtras ? c.antes : c.despues);
    }
    tabla_->seleccionarRango(c.f1, c.c1, c.f2, c.c2);
    gestor_->marcarModificado();
    actualizarBarra();
    tabla_->redraw();
}

void Calculo::deshacer() {
    if (editando_) { cancelarEdicion(); return; }
    if (deshacer_.empty()) return;
    Cambio c = std::move(deshacer_.back());
    deshacer_.pop_back();
    aplicar(c, true);
    rehacer_.push_back(std::move(c));
}

void Calculo::rehacer() {
    if (rehacer_.empty()) return;
    Cambio c = std::move(rehacer_.back());
    rehacer_.pop_back();
    aplicar(c, false);
    deshacer_.push_back(std::move(c));
}

// ---- edicion de rangos ------------------------------------------------------------------------

void Calculo::borrarSeleccion() {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    if (libro_.copiarRango(hoja(), f1, c1, f2, c2).empty()) return;
    cambiar(f1, c1, f2, c2, [&]() {
        for (const Libro::CeldaGuardada& g : libro_.copiarRango(hoja(), f1, c1, f2, c2))
            libro_.poner(hoja(), g.f, g.c, "");   // el formato se queda
    });
    actualizarBarra();
}

void Calculo::copiar(bool cortar) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    copiado_.tsv = libro_.aTsv(hoja(), f1, c1, f2, c2);
    if (copiado_.tsv.empty()) copiado_.tsv = "\n";
    copiado_.hoja = hoja();
    copiado_.f1 = f1; copiado_.c1 = c1; copiado_.f2 = f2; copiado_.c2 = c2;
    copiado_.celdas = libro_.copiarRango(hoja(), f1, c1, f2, c2);
    Fl::copy(copiado_.tsv.c_str(), static_cast<int>(copiado_.tsv.size()), 1);   // portapapeles
    Fl::copy(copiado_.tsv.c_str(), static_cast<int>(copiado_.tsv.size()), 0);   // seleccion (clic central)
    if (cortar) borrarSeleccion();
}

void Calculo::pegar(const char* texto) {
    if (!texto || !*texto) return;
    confirmarEdicion();
    int f0 = tabla_->filaSel(), c0 = tabla_->colSel();
    if (copiado_.hoja >= 0 && copiado_.tsv == texto) {
        // vino de esta ventana: se pegan formulas (desplazadas) y formatos
        int df = f0 - copiado_.f1, dc = c0 - copiado_.c1;
        int f2 = std::min(Libro::FILAS - 1, copiado_.f2 + df), c2 = std::min(Libro::COLUMNAS - 1, copiado_.c2 + dc);
        cambiar(f0, c0, f2, c2, [&]() {
            std::vector<Libro::CeldaGuardada> nuevas;
            for (Libro::CeldaGuardada g : copiado_.celdas) {
                g.crudo = libro_.desplazar(g.crudo, df, dc);
                g.f += df;
                g.c += dc;
                if (g.f < Libro::FILAS && g.c < Libro::COLUMNAS) nuevas.push_back(g);
            }
            libro_.restaurarRango(hoja(), f0, c0, f2, c2, nuevas);
        });
        tabla_->seleccionarRango(f0, c0, f2, c2);
        actualizarBarra();
        return;
    }
    // texto de otro programa: tabla separada por tabuladores
    auto filas = Libro::leerTsv(texto);
    if (filas.empty()) return;
    size_t ancho = 0;
    for (auto& f : filas) ancho = std::max(ancho, f.size());
    int f2 = std::min(Libro::FILAS - 1, f0 + static_cast<int>(filas.size()) - 1);
    int c2 = std::min(Libro::COLUMNAS - 1, c0 + static_cast<int>(ancho) - 1);
    cambiar(f0, c0, f2, c2, [&]() {
        for (int i = 0; f0 + i <= f2; i++)
            for (int j = 0; c0 + j <= c2; j++)
                libro_.poner(hoja(), f0 + i, c0 + j, j < static_cast<int>(filas[i].size()) ? filas[i][j] : "");
    });
    tabla_->seleccionarRango(f0, c0, f2, c2);
    actualizarBarra();
}

void Calculo::rellenar(int hastaF, int hastaC) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    int a = std::min(f1, hastaF), b = std::max(f2, hastaF), p = std::min(c1, hastaC), q = std::max(c2, hastaC);
    if (a == f1 && b == f2 && p == c1 && q == c2) return;
    cambiar(a, p, b, q, [&]() { libro_.rellenar(hoja(), f1, c1, f2, c2, hastaF, hastaC); });
    tabla_->seleccionarRango(a, p, b, q);
    actualizarBarra();
}

// Ctrl+D / Ctrl+R: copia la primera fila (o columna) del rango al resto.
void Calculo::rellenarHacia(bool abajo) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    if (abajo && f2 == f1) { if (f1 == 0) return; f1--; }   // una sola fila: copia la de arriba
    if (!abajo && c2 == c1) { if (c1 == 0) return; c1--; }
    cambiar(f1, c1, f2, c2, [&]() {
        for (int f = abajo ? f1 + 1 : f1; f <= f2; f++)
            for (int c = abajo ? c1 : c1 + 1; c <= c2; c++) {
                int fo = abajo ? f1 : f, co = abajo ? c : c1;
                libro_.ponerFormato(hoja(), f, c, libro_.formato(hoja(), fo, co));
                libro_.poner(hoja(), f, c, libro_.desplazar(libro_.crudo(hoja(), fo, co), f - fo, c - co));
            }
    });
    actualizarBarra();
}

void Calculo::ordenar(bool ascendente) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    if (!tabla_->rangoMultiple()) {
        // sin rango: toda el area usada, por la columna activa (con la primera fila como titulo si es texto)
        int uf, uc;
        libro_.areaUsada(hoja(), uf, uc);
        if (uf < 1) return;
        f1 = 0; c1 = 0; f2 = uf; c2 = uc;
        Valor v0 = libro_.valor(hoja(), 0, tabla_->colSel()), v1 = libro_.valor(hoja(), 1, tabla_->colSel());
        if (v0.tipo == Valor::TEXTO && v1.tipo != Valor::TEXTO) f1 = 1;
    }
    for (const Libro::Combinada& m : libro_.combinadas(hoja()))
        if (m.toca(f1, c1, f2, c2)) { fl_message("No se puede ordenar un rango con celdas combinadas.\nSepárelas antes (Formato/Separar celdas)."); return; }
    int clave = tabla_->colSel();
    cambiar(f1, c1, f2, c2, [&]() { libro_.ordenar(hoja(), f1, c1, f2, c2, clave, ascendente); });
    actualizarBarra();
}

// ---- formato ---------------------------------------------------------------------------------

void Calculo::combinarCeldas(bool combinar) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    int h = hoja();
    if (combinar) {
        if (f1 == f2 && c1 == c2) { fl_message("Seleccione varias celdas para combinarlas."); return; }
        if (static_cast<long long>(f2 - f1 + 1) * (c2 - c1 + 1) > 100000) { fl_message("El rango es demasiado grande para combinarlo."); return; }
        bool hayMas = false;
        libro_.recorrer(h, [&](int f, int c, const std::string& crudo, const Formato&) {
            if (f >= f1 && f <= f2 && c >= c1 && c <= c2 && !(f == f1 && c == c1) && !crudo.empty()) hayMas = true;
        });
        if (hayMas && fl_choice("Al combinar solo se conserva el contenido de la celda de arriba a la izquierda (%s).\n"
                                "¿Combinar de todos modos?", "Cancelar", "Combinar", nullptr,
                                Libro::nombreCelda(f1, c1).c_str()) != 1) return;
    } else if (libro_.combinadas(h).empty()) return;
    Cambio c;
    c.hoja = h;
    c.f1 = f1; c.c1 = c1; c.f2 = f2; c.c2 = c2;
    c.todoAntes = std::make_shared<Libro::Instantanea>(libro_.instantanea());
    bool hecho = combinar ? libro_.combinar(h, f1, c1, f2, c2) : libro_.descombinar(h, f1, c1, f2, c2) > 0;
    if (!hecho) return;
    apilar(std::move(c));
    gestor_->marcarModificado();
    tabla_->seleccionar(f1, c1);
    if (!combinar) tabla_->seleccionarRango(f1, c1, f2, c2);
    actualizarBarra();
    tabla_->redraw();
}

void Calculo::alternarNegrita() {
    confirmarEdicion();
    int f1, c1, f2, c2;
    rangoAFormatear(f1, c1, f2, c2);
    bool poner = !libro_.formato(hoja(), tabla_->filaSel(), tabla_->colSel()).negrita;
    cambiar(f1, c1, f2, c2, [&]() {
        for (int f = f1; f <= f2; f++)
            for (int c = c1; c <= c2; c++) {
                Formato fmt = libro_.formato(hoja(), f, c);
                fmt.negrita = poner;
                libro_.ponerFormato(hoja(), f, c, fmt);
            }
    });
}

void Calculo::ponerTipoFormato(Formato::Tipo t) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    rangoAFormatear(f1, c1, f2, c2);
    cambiar(f1, c1, f2, c2, [&]() {
        for (int f = f1; f <= f2; f++)
            for (int c = c1; c <= c2; c++) {
                Formato fmt = libro_.formato(hoja(), f, c);
                fmt.tipo = t;
                fmt.decimales = t == Formato::PORCENTAJE ? 0 : 2;
                libro_.ponerFormato(hoja(), f, c, fmt);
            }
    });
}

namespace {

// Colores para elegir rapido (como en las hojas conocidas); "Otro..." abre el selector.
struct ColorNombrado { const char* nombre; long rgb; };
const ColorNombrado COLORES[] = {
    {"Sin color", Formato::SIN_COLOR}, {"Amarillo", 0xFFF2A8}, {"Verde", 0xC6EFCE}, {"Celeste", 0xDDEBF7},
    {"Naranja", 0xFCE4D6}, {"Gris", 0xE7E6E6}, {"Rojo", 0xC00000}, {"Azul", 0x1F4E79}, {"Negro", 0x000000},
};
const int CANT_COLORES = sizeof COLORES / sizeof COLORES[0];

// Un desplegable de colores; si el actual no esta en la lista, se agrega como "Actual".
class EleccionColor : public Fl_Choice {
public:
    EleccionColor(int x, int y, int w, int h, const char* l, long actual) : Fl_Choice(x, y, w, h, l), elegido_(actual) {
        int sel = -1;
        for (int i = 0; i < CANT_COLORES; i++) {
            add(COLORES[i].nombre);
            if (COLORES[i].rgb == actual) sel = i;
        }
        add("Otro...");
        if (sel < 0) { add("Actual"); sel = CANT_COLORES + 1; }
        value(sel);
        callback([](Fl_Widget* w, void*) { static_cast<EleccionColor*>(w)->cambio(); });
    }
    long color() const { return elegido_; }

private:
    long elegido_;
    void cambio() {
        int v = value();
        if (v < CANT_COLORES) { elegido_ = COLORES[v].rgb; return; }
        if (v == CANT_COLORES) {   // Otro...
            uchar r = 255, g = 255, b = 255;
            if (elegido_ != Formato::SIN_COLOR) { r = (elegido_ >> 16) & 255; g = (elegido_ >> 8) & 255; b = elegido_ & 255; }
            if (fl_color_chooser("Elegir color", r, g, b)) elegido_ = (long(r) << 16) | (long(g) << 8) | b;
        }
    }
};

}  // namespace

void Calculo::rangoAFormatear(int& f1, int& c1, int& f2, int& c2) {
    tabla_->rango(f1, c1, f2, c2);
    // Una columna entera son 65 536 celdas: se recorta al area usada. Un rango
    // normal (aunque este vacio, para ponerle fondo o bordes) se respeta.
    if (static_cast<long long>(f2 - f1 + 1) * (c2 - c1 + 1) <= 100000) return;
    int uf, uc;
    libro_.areaUsada(hoja(), uf, uc);
    f2 = std::min(f2, std::max(uf, f1));
    c2 = std::min(c2, std::max(uc, c1));
}

void Calculo::dialogoFormato() {
    confirmarEdicion();
    Formato actual = libro_.formato(hoja(), tabla_->filaSel(), tabla_->colSel());
    Fl_Window d(320, 270, "Formato de celdas");
    Fl_Choice tipo(110, 15, 190, 25, "Tipo:");
    tipo.add("General|Número|Porcentaje|Moneda|Fecha|Texto");
    tipo.value(actual.tipo);
    Fl_Spinner dec(110, 50, 70, 25, "Decimales:");
    dec.range(0, 10);
    dec.step(1);
    dec.value(actual.decimales);
    Fl_Choice alin(110, 85, 190, 25, "Alineación:");
    alin.add("Automática|Izquierda|Centro|Derecha");
    alin.value(actual.alineacion);
    Fl_Check_Button neg(110, 118, 190, 25, "Negrita");
    neg.value(actual.negrita);
    EleccionColor fondo(110, 150, 190, 25, "Fondo:", actual.fondo);
    EleccionColor letra(110, 185, 190, 25, "Letra:", actual.colorLetra);
    Fl_Button cancelar(110, 230, 90, 28, "Cancelar");
    Fl_Return_Button aceptar(210, 230, 90, 28, "Aceptar");
    d.end();
    d.set_modal();
    int resultado = 0;
    cancelar.callback([](Fl_Widget* w, void* r) { *static_cast<int*>(r) = 2; w->window()->hide(); }, &resultado);
    aceptar.callback([](Fl_Widget* w, void* r) { *static_cast<int*>(r) = 1; w->window()->hide(); }, &resultado);
    d.show();
    while (d.shown()) Fl::wait();
    if (resultado != 1) return;

    int f1, c1, f2, c2;
    rangoAFormatear(f1, c1, f2, c2);
    cambiar(f1, c1, f2, c2, [&]() {
        for (int f = f1; f <= f2; f++)
            for (int c = c1; c <= c2; c++) {
                Formato nuevo = libro_.formato(hoja(), f, c);   // los bordes de cada celda se quedan
                nuevo.tipo = static_cast<Formato::Tipo>(tipo.value());
                nuevo.decimales = static_cast<int>(dec.value());
                nuevo.alineacion = static_cast<Formato::Alineacion>(alin.value());
                nuevo.negrita = neg.value() != 0;
                nuevo.fondo = fondo.color();
                nuevo.colorLetra = letra.color();
                libro_.ponerFormato(hoja(), f, c, nuevo);
            }
    });
    actualizarBarra();
    tabla_->redraw();
}

void Calculo::ponerBordes(int tipo) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    rangoAFormatear(f1, c1, f2, c2);
    const int TODOS = Formato::ARRIBA | Formato::ABAJO | Formato::IZQ | Formato::DER;
    cambiar(f1, c1, f2, c2, [&]() {
        for (int f = f1; f <= f2; f++)
            for (int c = c1; c <= c2; c++) {
                Formato fmt = libro_.formato(hoja(), f, c);
                switch (tipo) {
                    case 0: fmt.bordes = TODOS; break;               // todos
                    case 1:                                          // contorno del rango
                        fmt.bordes &= ~TODOS;
                        if (f == f1) fmt.bordes |= Formato::ARRIBA;
                        if (f == f2) fmt.bordes |= Formato::ABAJO;
                        if (c == c1) fmt.bordes |= Formato::IZQ;
                        if (c == c2) fmt.bordes |= Formato::DER;
                        break;
                    case 2: if (f == f2) fmt.bordes |= Formato::ABAJO; break;   // linea abajo
                    default: fmt.bordes = 0;                         // quitar
                }
                libro_.ponerFormato(hoja(), f, c, fmt);
            }
    });
    tabla_->redraw();
}

void Calculo::anchoColumna() {
    int c = tabla_->colSel();
    std::string actual = std::to_string(libro_.anchoColumna(hoja(), c));
    const char* r = fl_input("Ancho de la columna %s (en pixeles):", actual.c_str(), Formula::nombreColumna(c).c_str());
    if (!r) return;
    int w = std::atoi(r);
    if (w < 12 || w > 2000) { fl_alert("El ancho debe estar entre 12 y 2000."); return; }
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    for (int k = c1; k <= std::min(c2, c1 + 200); k++) {
        libro_.ponerAnchoColumna(hoja(), k, w);
        tabla_->col_width(k, w);
    }
    gestor_->marcarModificado();
    tabla_->redraw();
}

// ---- menu contextual, impresion -----------------------------------------------------------------

void Calculo::menuContextual(int x, int y) {
    Fl_Menu_Item items[] = {
        {"Cortar", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Copiar", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Pegar", 0, nullptr, nullptr, FL_MENU_DIVIDER, 0, 0, 0, 0},
        {"Borrar contenido", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Formato de celdas...", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Combinar celdas", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Separar celdas", 0, nullptr, nullptr, FL_MENU_DIVIDER, 0, 0, 0, 0},
        {"Insertar filas", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Eliminar filas", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Insertar columnas", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {"Eliminar columnas", 0, nullptr, nullptr, 0, 0, 0, 0, 0},
        {nullptr, 0, nullptr, nullptr, 0, 0, 0, 0, 0},
    };
    (void)x; (void)y;
    const Fl_Menu_Item* m = items->popup(Fl::event_x(), Fl::event_y());
    if (!m) return;
    int i = static_cast<int>(m - items);
    switch (i) {
        case 0: copiar(true); break;
        case 1: copiar(false); break;
        case 2: Fl::paste(*tabla_, 1); break;
        case 3: borrarSeleccion(); break;
        case 4: dialogoFormato(); break;
        case 5: combinarCeldas(true); break;
        case 6: combinarCeldas(false); break;
        case 7: estructura(true, true); break;
        case 8: estructura(true, false); break;
        case 9: estructura(false, true); break;
        case 10: estructura(false, false); break;
    }
}

void Calculo::imprimir() {
    confirmarEdicion();
    std::string err;
    if (!impresion_calc::imprimir(libro_, hoja(), err) && !err.empty()) fl_alert("%s", err.c_str());
}

void Calculo::exportarPdf() {
    confirmarEdicion();
    std::string sugerido = gestor_->ruta().empty() ? "hoja.pdf" : archivo::cambiarExtension(archivo::nombre(gestor_->ruta()), "pdf");
    std::string err;
    if (!impresion_calc::exportarPdf(libro_, hoja(), sugerido, err) && !err.empty()) fl_alert("%s", err.c_str());
}

void Calculo::graficar() {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    if (!tabla_->rangoMultiple()) {   // sin rango: toda la tabla
        int uf, uc;
        libro_.areaUsada(hoja(), uf, uc);
        f1 = c1 = 0; f2 = uf; c2 = uc;
    }
    DatosGrafico d = DatosGrafico::deRango(libro_, hoja(), f1, c1, f2, c2);
    if (!d.error.empty()) { fl_alert("%s\n\nElige un rango con números (y, si quieres, títulos en la primera fila y columna).", d.error.c_str()); return; }
    std::string titulo = d.series.size() == 1 ? d.series[0].nombre : libro_.nombreHoja(hoja());
    grafico::mostrar(d, titulo);
}

void Calculo::estructura(bool filas, bool insertar) {
    confirmarEdicion();
    int f1, c1, f2, c2;
    tabla_->rango(f1, c1, f2, c2);
    int desde = filas ? f1 : c1;
    int n = filas ? f2 - f1 + 1 : c2 - c1 + 1;
    int h = hoja();
    if (insertar) {
        // lo que cae fuera de la hoja se pierde: avisar antes
        int uf, uc;
        libro_.areaUsada(h, uf, uc);
        int ultimo = filas ? uf : uc, limite = filas ? Libro::FILAS : Libro::COLUMNAS;
        if (ultimo + n >= limite &&
            fl_choice("Hay datos al final de la hoja que quedarían fuera. ¿Insertar de todos modos?",
                      "Cancelar", "Insertar", nullptr) != 1) return;
    }
    Cambio c;
    c.hoja = h;
    c.f1 = f1; c.c1 = c1; c.f2 = f2; c.c2 = c2;
    c.todoAntes = std::make_shared<Libro::Instantanea>(libro_.instantanea());
    if (insertar) filas ? libro_.insertarFilas(h, desde, n) : libro_.insertarColumnas(h, desde, n);
    else filas ? libro_.eliminarFilas(h, desde, n) : libro_.eliminarColumnas(h, desde, n);
    apilar(std::move(c));
    gestor_->marcarModificado();
    if (!filas) tabla_->recargarAnchos();
    actualizarBarra();
    tabla_->redraw();
}

// ---- buscar y reemplazar -------------------------------------------------------------------

void Calculo::abrirBuscar(bool conReemplazo) {
    confirmarEdicion();
    if (!buscar_) {
        buscar_.reset(new DialogoBuscarCalc());
        buscar_->alBuscar = [this](bool atras) { buscarSiguiente(atras); };
        buscar_->alReemplazar = [this]() { reemplazarActual(); };
        buscar_->alReemplazarTodo = [this]() { reemplazarTodo(); };
    }
    buscar_->mostrar(conReemplazo, window_);
}

bool Calculo::buscarSiguiente(bool atras) {
    if (!buscar_ || !buscar_->hayBusqueda()) { abrirBuscar(false); return false; }
    confirmarEdicion();
    busqueda::Opciones o = buscar_->opciones();
    busqueda::Posicion r;
    bool vuelta;
    if (!busqueda::siguiente(libro_, o, {hoja(), tabla_->filaSel(), tabla_->colSel()}, atras, r, vuelta)) {
        fl_message("No se encontró «%s».", o.texto.c_str());
        return false;
    }
    if (r.h != hoja()) cambiarHoja(r.h);
    irA(r.f, r.c);
    aviso_ = vuelta ? (atras ? "Se llegó al principio; se sigue desde el final." : "Se llegó al final; se sigue desde el principio.") : "";
    actualizarEstado();
    return true;
}

void Calculo::reemplazarActual() {
    confirmarEdicion();
    busqueda::Opciones o = buscar_->opciones();
    int f = tabla_->filaSel(), c = tabla_->colSel(), veces;
    std::string nuevo;
    // la celda activa se reemplaza solo si coincide; si no, primero se busca
    if (busqueda::coincide(libro_, o, hoja(), f, c) &&
        busqueda::reemplazarEn(libro_, o, hoja(), f, c, buscar_->reemplazo(), nuevo, veces)) {
        cambiar(f, c, f, c, [&]() { libro_.poner(hoja(), f, c, nuevo); });
        actualizarBarra();
        tabla_->redraw();
    }
    buscarSiguiente(false);
}

void Calculo::reemplazarTodo() {
    confirmarEdicion();
    busqueda::Opciones o = buscar_->opciones();
    if (o.texto.empty()) return;
    Cambio cb;
    cb.hoja = hoja();
    cb.f1 = cb.f2 = tabla_->filaSel();
    cb.c1 = cb.c2 = tabla_->colSel();
    cb.todoAntes = std::make_shared<Libro::Instantanea>(libro_.instantanea());
    int celdas = 0;
    int veces = busqueda::reemplazarTodo(libro_, o, hoja(), buscar_->reemplazo(), celdas);
    if (veces == 0) {
        fl_message(o.enFormulas ? "No se encontró «%s»." : "No se encontró «%s» fuera de las fórmulas.", o.texto.c_str());
        return;
    }
    apilar(std::move(cb));
    gestor_->marcarModificado();
    actualizarBarra();
    tabla_->redraw();
    aviso_ = "Se reemplazó " + std::to_string(veces) + (veces == 1 ? " vez" : " veces") + " en " +
                   std::to_string(celdas) + (celdas == 1 ? " celda." : " celdas.");
    actualizarEstado();
}
