#include <memory>
#include <new>
#include <stdexcept>
#include "gestor_archivo.h"
#include "plataforma.h"
#include "estilo.h"
#include <FL/Fl.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <ctime>
#include "archivo.h"
#include "config.h"
#include "odf.h"
#include "zip.h"
#include <utility>
#include <functional>

GestorArchivo::GestorArchivo(Fl_Window* ventana, const std::string& tituloBase, const std::string& idModulo,
                             std::vector<FormatoArchivo> formatos, std::function<void()> limpiar)
    : ventana_(ventana), tituloBase_(tituloBase), idModulo_(idModulo),
      formatos_(std::move(formatos)), limpiar_(std::move(limpiar)) {
    ventana_->callback(cb_salir, this);  // la X de la ventana tambien pregunta por cambios
    actualizarTitulo();
    programarAutoguardado();
}

GestorArchivo::~GestorArchivo() {
    Fl::remove_timeout(cb_autoguardar, this);
    esperarAutoguardado();
}

void GestorArchivo::agregarMenuArchivo(Fl_Menu_Bar* menu) {
    menu_ = menu;
    menu->add("Archivo/Nuevo",        FL_COMMAND + 'n',            cb_nuevo,       this);
    menu->add("Archivo/Abrir...",     FL_COMMAND + 'o',            cb_abrir,       this);
    menu->add("Archivo/Recientes",    0, nullptr, nullptr, FL_SUBMENU);
    menu->add("Archivo/Guardar",      FL_COMMAND + 's',            cb_guardar,     this);
    menu->add("Archivo/Guardar como...", FL_COMMAND + FL_SHIFT + 's', cb_guardarComo, this, FL_MENU_DIVIDER);
    actualizarRecientes();
}

void GestorArchivo::agregarSalir(Fl_Menu_Bar* menu) {
    menu->add("Archivo/Accesibilidad...", 0, [](Fl_Widget*, void*) { estilo_visual::dialogoAccesibilidad(); }, nullptr, FL_MENU_DIVIDER);
    menu->add("Archivo/Salir", FL_COMMAND + 'q', cb_salir, this);
}

// ---- callbacks estaticos -------------------------------------------------

void GestorArchivo::cb_nuevo(Fl_Widget*, void* v)       { static_cast<GestorArchivo*>(v)->nuevo(); }
void GestorArchivo::cb_abrir(Fl_Widget*, void* v)       { static_cast<GestorArchivo*>(v)->abrir(); }
void GestorArchivo::cb_guardar(Fl_Widget*, void* v)     { static_cast<GestorArchivo*>(v)->guardar(); }
void GestorArchivo::cb_guardarComo(Fl_Widget*, void* v) { static_cast<GestorArchivo*>(v)->guardarComo(); }

void GestorArchivo::cb_salir(Fl_Widget*, void* v) {
    // Escape tambien dispara el callback de la ventana; no queremos cerrar por eso.
    if (Fl::event() == FL_SHORTCUT && Fl::event_key() == FL_Escape) return;
    static_cast<GestorArchivo*>(v)->salir();
}

void GestorArchivo::cb_reciente(Fl_Widget*, void* v) {
    Reciente* r = static_cast<Reciente*>(v);
    GestorArchivo* g = r->gestor;
    std::string ruta = r->ruta;   // copia: abrir reconstruye el menu y libera r
    if (!archivo::existe(ruta)) {
        fl_alert("El archivo ya no existe:\n%s", ruta.c_str());
        Config::global().quitarReciente(ruta);
        g->actualizarRecientes();
        return;
    }
    if (g->confirmarDescartar()) g->abrirRuta(ruta);
}

// Medido en la ASUS con una hoja de 50 000 celdas: armar el ODS tarda ~0.65 s,
// comprimirlo ~0.4 s y escribirlo ~0.06 s. Lo segundo y lo tercero van a otro hilo
// (con la compresion mas rapida de zlib), y todo espera una pausa al escribir.
void GestorArchivo::cb_autoguardar(void* v) {
    const double PAUSA = 2.0;   // segundos sin editar antes de guardar la copia
    GestorArchivo* g = static_cast<GestorArchivo*>(v);
    g->esperarAutoguardado();
    if (g->modificado_ && g->cambiosSinAutoguardar_ && g->formatos_[0].guardar) {
        double quieto = std::chrono::duration<double>(std::chrono::steady_clock::now() - g->ultimaEdicion_).count();
        if (quieto < PAUSA) {
            Fl::add_timeout(PAUSA - quieto + 0.1, cb_autoguardar, g);   // esta escribiendo: un poco mas tarde
            return;
        }
        std::string ruta = g->rutaRecuperacion();
        std::string error;
        if (archivo::crearDirectorios(archivo::directorio(ruta))) {
            std::vector<zip::Entrada> partes;
            bool diferido = false;
            // se quita siempre, aunque guardar() lance (sin memoria): si no, el
            // proximo "Guardar" llamaria a una funcion con referencias muertas
            struct Quitar { ~Quitar() { odf::alEmpaquetar = nullptr; } } quitar;
            odf::alEmpaquetar = [&](const std::string&, std::vector<zip::Entrada> p) { partes = std::move(p); diferido = true; };
            bool ok = false;
            try {
                ok = g->formatos_[0].guardar(ruta, error);
            } catch (const std::exception&) {
                ok = false;   // el autoguardado no debe cerrar el programa; se reintenta luego
            }
            std::string info = g->rutaActual_ + "\n";
            if (ok && diferido) {
                g->cambiosSinAutoguardar_ = false;
                g->hiloAutoguardado_ = std::thread([g, ruta, info, partes = std::move(partes)]() {
                    if (!archivo::escribir(ruta, zip::crear(partes, 1)) || !archivo::escribir(ruta + ".info", info))
                        g->autoguardadoFallo_ = true;
                });
            } else if (ok) {   // un formato que no es ODF: ya quedo escrito
                archivo::escribir(ruta + ".info", info);
                g->cambiosSinAutoguardar_ = false;
            }
        }
    }
    g->programarAutoguardado();
}

void GestorArchivo::esperarAutoguardado() {
    if (hiloAutoguardado_.joinable()) hiloAutoguardado_.join();
    if (autoguardadoFallo_.exchange(false)) cambiosSinAutoguardar_ = true;
}

// ---- acciones --------------------------------------------------------------

void GestorArchivo::marcarModificado() {
    cambiosSinAutoguardar_ = true;
    ultimaEdicion_ = std::chrono::steady_clock::now();
    if (modificado_) return;
    modificado_ = true;
    actualizarTitulo();
}

void GestorArchivo::nuevo() {
    if (!confirmarDescartar()) return;
    limpiar_();
    rutaActual_.clear();
    formatoActual_ = 0;
    dejarLimpio();
}

void GestorArchivo::abrir() {
    if (!confirmarDescartar()) return;
    std::string dir = rutaActual_.empty() ? Config::global().texto("general.ultimo_dir") : archivo::directorio(rutaActual_);
    Fl_File_Chooser fc(dir.c_str(), filtro(false).c_str(), Fl_File_Chooser::SINGLE, "Abrir");
    fc.preview(0);   // la vista previa carga imagenes: lento en equipos viejos
    fc.show();
    while (fc.shown()) Fl::wait();
    if (fc.count() == 0 || !fc.value()) return;
    abrirRuta(fc.value());   // copia el texto: value() apunta a un buffer interno
}

// Un archivo dañado o enorme no debe cerrar el programa (y perder lo de las otras
// ventanas): sin memoria, se avisa como cualquier otro error.
bool GestorArchivo::cargarSeguro(int f, const std::string& ruta, std::string& error) {
    long long tam = archivo::tamano(ruta);
    if (tam > MAX_ARCHIVO) {
        error = "El archivo ocupa " + std::to_string(tam >> 20) + " MB; el máximo que se abre es " +
                std::to_string(MAX_ARCHIVO >> 20) + " MB.";
        return false;
    }
    try {
        return formatos_[f].cargar(ruta, error);
    } catch (const std::bad_alloc&) {
        error = "No hay memoria suficiente para abrir este archivo.";
    } catch (const std::exception& e) {
        error = std::string("Error interno al leer el archivo: ") + e.what();
    }
    return false;
}

bool GestorArchivo::abrirRuta(const std::string& rutaDada) {
    // ruta absoluta: la de la linea de comandos puede ser relativa, y la lista de
    // recientes se usa desde otros programas y otras carpetas
    std::string ruta = archivo::absoluta(rutaDada);
    int f = formatoPorExtension(ruta, false);
    if (f < 0) {
        fl_alert("Este programa no sabe abrir archivos .%s:\n%s", archivo::extension(ruta).c_str(), ruta.c_str());
        return false;
    }
    std::string error;
    fl_cursor(FL_CURSOR_WAIT);
    Fl::flush();
    bool ok = cargarSeguro(f, ruta, error);
    fl_cursor(FL_CURSOR_DEFAULT);
    if (!ok) {
        fl_alert("No se pudo abrir el archivo:\n%s\n\n%s", ruta.c_str(), error.c_str());
        limpiar_();   // el modulo pudo quedar a medio cargar
        rutaActual_.clear();
        formatoActual_ = 0;
        dejarLimpio();
        return false;
    }
    rutaActual_ = ruta;
    formatoActual_ = f;
    Config::global().agregarReciente(ruta);
    Config::global().poner("general.ultimo_dir", archivo::directorio(ruta));
    dejarLimpio();
    // Avisos que no impiden abrir: se muestran cuando el bucle de eventos ya corre,
    // asi la ventana aparece primero con el documento detras del mensaje.
    if (!error.empty())
        Fl::add_timeout(0.0, [](void* v) {
            std::unique_ptr<std::string> m(static_cast<std::string*>(v));
            fl_message("%s", m->c_str());
        }, new std::string(error));
    return true;
}

bool GestorArchivo::guardar() {
    if (rutaActual_.empty() || !formatos_[formatoActual_].guardar) return guardarComo();
    if (antesDeGuardar_) antesDeGuardar_();
    return escribirEn(rutaActual_, formatoActual_);
}

bool GestorArchivo::guardarComo() {
    if (antesDeGuardar_) antesDeGuardar_();
    std::string inicial = rutaActual_;
    if (inicial.empty()) inicial = Config::global().texto("general.ultimo_dir");
    else if (!formatos_[formatoActual_].guardar) inicial = archivo::cambiarExtension(inicial, formatos_[0].ext);

    Fl_File_Chooser fc(inicial.c_str(), filtro(true).c_str(), Fl_File_Chooser::CREATE, "Guardar como");
    fc.preview(0);
    fc.show();
    while (fc.shown()) Fl::wait();
    if (fc.count() == 0 || !fc.value()) return false;
    std::string ruta = fc.value();

    // Sin extension conocida: se agrega la del filtro elegido (o la nativa).
    int f = formatoPorExtension(ruta, true);
    if (f < 0) {
        int elegido = fc.filter_value();
        std::vector<int> guardables;
        for (size_t i = 0; i < formatos_.size(); i++) if (formatos_[i].guardar) guardables.push_back(static_cast<int>(i));
        f = (elegido >= 0 && elegido < static_cast<int>(guardables.size())) ? guardables[elegido] : 0;
        ruta += "." + formatos_[f].ext;
    }

    if (ruta != rutaActual_ && archivo::existe(ruta)) {
        if (fl_choice("El archivo ya existe:\n%s\n\n¿Quieres reemplazarlo?",
                      "Cancelar", "Reemplazar", nullptr, ruta.c_str()) != 1)
            return false;
    }
    if (formatos_[f].conPerdida &&
        fl_choice("El formato %s no guarda todo (por ejemplo, el formato o las hojas extra).\n"
                  "Para conservarlo todo usa %s.",
                  "Cancelar", "Guardar igual", nullptr,
                  formatos_[f].descripcion.c_str(), formatos_[0].descripcion.c_str()) != 1)
        return false;
    return escribirEn(ruta, f);
}

void GestorArchivo::salir() {
    if (!confirmarDescartar()) return;
    borrarRecuperacion();
    ventana_->hide();
}

// ---- ayudantes -------------------------------------------------------------

int GestorArchivo::formatoPorExtension(const std::string& ruta, bool paraGuardar) const {
    std::string ext = archivo::extension(ruta);
    for (size_t i = 0; i < formatos_.size(); i++) {
        if (formatos_[i].ext != ext) continue;
        if (paraGuardar ? !formatos_[i].guardar : !formatos_[i].cargar) continue;
        return static_cast<int>(i);
    }
    return -1;
}

// Filtro para Fl_File_Chooser: "Todos (*.{odt,txt})\tDocumento ODF (*.odt)\t..."
std::string GestorArchivo::filtro(bool paraGuardar) const {
    std::string todos, partes;
    for (const FormatoArchivo& f : formatos_) {
        if (paraGuardar ? !f.guardar : !f.cargar) continue;
        if (!todos.empty()) todos += ",";
        todos += f.ext;
        partes += "\t" + f.descripcion + " (*." + f.ext + ")";
    }
    if (paraGuardar) return partes.substr(1);   // al guardar, cada filtro dice que formato usar
    return "Todos los compatibles (*.{" + todos + "})" + partes + "\tTodos los archivos (*)";
}

bool GestorArchivo::escribirEn(const std::string& rutaDada, int formato) {
    std::string ruta = archivo::absoluta(rutaDada);
    std::string error;
    fl_cursor(FL_CURSOR_WAIT);
    Fl::flush();
    bool ok = formatos_[formato].guardar(ruta, error);
    fl_cursor(FL_CURSOR_DEFAULT);
    if (!ok) {
        fl_alert("No se pudo guardar el archivo:\n%s\n\n%s", ruta.c_str(), error.c_str());
        return false;                    // modificado() sigue en true: no se pierde el aviso
    }
    rutaActual_ = ruta;
    formatoActual_ = formato;
    Config::global().agregarReciente(ruta);
    Config::global().poner("general.ultimo_dir", archivo::directorio(ruta));
    dejarLimpio();
    return true;
}

void GestorArchivo::dejarLimpio() {
    modificado_ = false;
    cambiosSinAutoguardar_ = false;
    borrarRecuperacion();
    actualizarTitulo();
    actualizarRecientes();
}

bool GestorArchivo::confirmarDescartar() {
    if (!modificado_) return true;
    int r = fl_choice("El documento tiene cambios sin guardar.",
                      "Cancelar", "Guardar", "Descartar");
    if (r == 1) return guardar();        // si guardar se cancela o falla, no seguimos
    return r == 2;
}

void GestorArchivo::actualizarTitulo() {
    std::string nombre = rutaActual_.empty() ? "Sin título" : archivo::nombre(rutaActual_);
    tituloVentana_ = std::string(modificado_ ? "*" : "") + nombre + " - " + tituloBase_;
    ventana_->label(tituloVentana_.c_str());
}

// Los nombres de archivo pueden tener caracteres especiales para los menus de FLTK.
static std::string escaparMenu(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '/' || c == '\\' || c == '&' || c == '_') r += '\\';
        r += c;
    }
    return r;
}

void GestorArchivo::actualizarRecientes() {
    if (!menu_) return;
    int idx = menu_->find_index("Archivo/Recientes");
    if (idx < 0) return;
    menu_->clear_submenu(idx);
    recientes_.clear();
    int n = 0;
    for (const std::string& r : Config::global().recientes()) {
        if (formatoPorExtension(r, false) < 0) continue;   // de otro modulo
        recientes_.emplace_back(new Reciente{this, r});
        std::string etiqueta = "Archivo/Recientes/" + std::to_string(++n) + ". " + escaparMenu(archivo::nombre(r));
        menu_->add(etiqueta.c_str(), 0, cb_reciente, recientes_.back().get());
    }
    if (n == 0) menu_->add("Archivo/Recientes/(vacío)", 0, nullptr, nullptr, FL_MENU_INACTIVE);
}

// ---- autoguardado y recuperacion -------------------------------------------

std::string GestorArchivo::rutaRecuperacion() const {
    return archivo::dirDatos() + "/recuperar/" + idModulo_ + "-" + std::to_string(plataforma::pid()) + "." + formatos_[0].ext;
}

void GestorArchivo::borrarRecuperacion() {
    esperarAutoguardado();   // que el hilo no la vuelva a escribir despues de borrarla
    std::string r = rutaRecuperacion();
    archivo::borrar(r);
    archivo::borrar(r + ".info");
}

void GestorArchivo::programarAutoguardado() {
    int seg = Config::global().entero("general.autoguardado_seg", 60);
    if (seg > 0) Fl::add_timeout(seg, cb_autoguardar, this);
}

bool GestorArchivo::ofrecerRecuperacion() {
    std::string dir = archivo::dirDatos() + "/recuperar";
    std::string prefijo = idModulo_ + "-", sufijo = "." + formatos_[0].ext;
    std::vector<std::string> encontrados;
    for (const std::string& n : plataforma::listar(dir)) {
        if (n.compare(0, prefijo.size(), prefijo) != 0) continue;
        if (n.size() <= sufijo.size() || n.compare(n.size() - sufijo.size(), sufijo.size(), sufijo) != 0) continue;
        int pid = std::atoi(n.c_str() + prefijo.size());
        if (plataforma::procesoVivo(pid)) continue;   // ese programa sigue abierto
        encontrados.push_back(dir + "/" + n);
    }

    bool recuperado = false;
    for (size_t i = 0; i < encontrados.size(); i++) {
        const std::string& r = encontrados[i];
        if (recuperado) {
            // Una ventana recupera un solo documento. Las otras copias NO se borran:
            // se ofrece abrirlas en otra ventana (que las vuelve a ofrecer al arrancar),
            // y si no, quedan para la proxima vez que se abra el programa.
            int quedan = static_cast<int>(encontrados.size() - i);
            const char* uno = "Hay otro documento que no se guardó.\n¿Quieres abrirlo en otra ventana?";
            const char* varios = "Hay %d documentos más que no se guardaron.\n¿Quieres abrirlos en otra ventana?";
            int r2 = quedan == 1 ? fl_choice("%s", "Más tarde", "Abrir", nullptr, uno)
                                 : fl_choice(varios, "Más tarde", "Abrir", nullptr, quedan);
            if (r2 == 1) {
                std::string exe = plataforma::rutaEjecutable();
                if (!plataforma::lanzar(exe, {exe}))
                    fl_alert("No se pudo abrir otra ventana. Las copias se ofrecerán la próxima vez.");
            }
            break;
        }
        std::string original;
        archivo::leer(r + ".info", original);
        while (!original.empty() && (original.back() == '\n' || original.back() == '\r')) original.pop_back();
        std::string cual = original.empty() ? "Un documento sin título" : "El documento\n" + original;
        int resp =
            fl_choice("%s no se guardó: el programa se cerró de golpe.\n"
                      "Hay una copia de hace poco. ¿Quieres recuperarla?",
                      "Más tarde", "Recuperar", "Descartar", cual.c_str());
        if (resp == 0) continue;
        if (resp == 1) {
            std::string error;
            if (cargarSeguro(0, r, error)) {
                rutaActual_ = original;
                formatoActual_ = original.empty() ? 0 : std::max(0, formatoPorExtension(original, true));
                modificado_ = true;
                cambiosSinAutoguardar_ = true;
                actualizarTitulo();
                recuperado = true;
            } else {
                fl_alert("No se pudo recuperar la copia:\n%s", error.c_str());
                continue;   // se deja para otro intento
            }
        }
        archivo::borrar(r);
        archivo::borrar(r + ".info");
    }
    return recuperado;
}
