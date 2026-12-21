#include "editor.h"
#include "plataforma.h"
#include "superficie_pdf.h"
#include "estilo.h"
#include "imagen_info.h"
#include "jpeg.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <FL/Fl.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_Image_Surface.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/Fl_JPEG_Image.H>
#include <memory>
#include <FL/Fl_Shared_Image.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Color_Chooser.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include "archivo.h"
#include "config.h"
#include "formatos_presenta.h"
#include <cstdlib>
#include <utility>

namespace {
const int ALTO_MENU = 25;
const int ANCHO_MINIATURAS = 190;
const int ASA = 8;
const int ALTO_NOTAS = 90;   // panel de notas del orador, debajo de la diapositiva
const int MAX_ANCHO_IMAGEN = 1366;   // las imagenes se guardan reducidas a esto
const int MAX_ALTO_IMAGEN = 768;
const size_t MAX_DESHACER = 50;
EditorPresenta* deMenu(void* v) { return static_cast<EditorPresenta*>(v); }
}

// ---- Miniaturas ------------------------------------------------------------------------

Miniaturas::Miniaturas(int x, int y, int w, int h, Presentacion* p, Dibujante* d)
    : Fl_Widget(x, y, w, h), p_(p), dib_(d) {}

int Miniaturas::altoItem() const { return (w() - 30) * 9 / 16 + 14; }

// Indice del hueco mas cercano a la altura ey (0 = antes de la primera).
int Miniaturas::indiceEn(int ey) const {
    int n = static_cast<int>(p_->diapositivas.size());
    int i = (ey - y() - 2 + desplazamiento_ + altoItem() / 2) / altoItem();
    return std::max(0, std::min(n, i));
}

void Miniaturas::invalidar(int i) {
    if (i < 0) cache_.clear();
    else if (i < static_cast<int>(cache_.size())) cache_[i].reset();
    cache_.resize(p_->diapositivas.size());
    actualizarBarra();
    redraw();
}

void Miniaturas::desplazar(int v) {
    desplazamiento_ = v;
    actualizarBarra();
    redraw();
}

void Miniaturas::actualizarBarra() {
    if (!barra) return;
    int total = static_cast<int>(p_->diapositivas.size()) * altoItem() + 8;
    desplazamiento_ = std::max(0, std::min(desplazamiento_, total - h()));
    barra->value(desplazamiento_, h(), 0, std::max(total, h()));
}

void Miniaturas::asegurarVisible(int i) {
    int y0 = i * altoItem(), y1 = y0 + altoItem() + 8;
    if (y0 < desplazamiento_) desplazamiento_ = y0;
    else if (y1 > desplazamiento_ + h()) desplazamiento_ = y1 - h();
    actualizarBarra();
    redraw();
}

void Miniaturas::draw() {
    fl_push_clip(x(), y(), w(), h());
    // gris claro; con alto contraste el fondo del tema (y el numero en su color)
    fl_color(estilo_visual::contrasteAplicado() == estilo_visual::NORMAL ? fl_rgb_color(225, 225, 225) : FL_BACKGROUND_COLOR);
    fl_rectf(x(), y(), w(), h());
    cache_.resize(p_->diapositivas.size());
    int ancho = w() - 30, alto = ancho * 9 / 16;
    for (int i = 0; i < static_cast<int>(p_->diapositivas.size()); i++) {
        int yy = y() + 6 + i * altoItem() - desplazamiento_;
        if (yy + altoItem() < y() || yy > y() + h()) continue;
        if (!cache_[i]) {
            // se dibuja al doble y se reduce: el texto chico queda mas legible
            Fl_Image_Surface sup(ancho, alto);
            Fl_Surface_Device::push_current(&sup);
            dib_->dibujar(p_->diapositivas[i], 0, 0, ancho, alto);
            Fl_Surface_Device::pop_current();
            cache_[i].reset(sup.image());
        }
        int xx = x() + 24;
        if (i == actual) {
            fl_color(FL_SELECTION_COLOR);
            fl_rectf(xx - 4, yy - 4, ancho + 8, alto + 8);
        }
        cache_[i]->draw(xx, yy);
        fl_color(FL_DARK3);
        fl_rect(xx, yy, ancho, alto);
        fl_color(FL_FOREGROUND_COLOR);   // el numero, sobre el fondo de la ventana
        fl_font(FL_HELVETICA, 11);
        fl_draw(std::to_string(i + 1).c_str(), x() + 2, yy, 18, 14, FL_ALIGN_RIGHT);
    }
    if (destino_ >= 0) {   // donde caeria la miniatura que se arrastra
        int yy = y() + 6 + destino_ * altoItem() - desplazamiento_ - 6;
        fl_color(FL_SELECTION_COLOR);
        fl_rectf(x() + 18, yy - 2, w() - 22, 4);
    }
    fl_pop_clip();
}

int Miniaturas::handle(int e) {
    switch (e) {
        case FL_PUSH: {
            int i = (Fl::event_y() - y() - 2 + desplazamiento_) / altoItem();
            arrastrada_ = destino_ = -1;
            if (i >= 0 && i < static_cast<int>(p_->diapositivas.size())) {
                if (alElegir) alElegir(i);
                arrastrada_ = i;
            }
            return 1;
        }
        case FL_DRAG: {
            if (arrastrada_ < 0) return 1;
            // cerca del borde, la lista se desplaza sola
            if (Fl::event_y() < y() + 10) desplazar(desplazamiento_ - altoItem() / 4);
            else if (Fl::event_y() > y() + h() - 10) desplazar(desplazamiento_ + altoItem() / 4);
            int d = indiceEn(Fl::event_y());
            // soltarla justo arriba o abajo de si misma no la mueve
            if (d == arrastrada_ || d == arrastrada_ + 1) d = -1;
            if (d != destino_) { destino_ = d; redraw(); }
            return 1;
        }
        case FL_RELEASE: {
            int desde = arrastrada_, hasta = destino_;
            arrastrada_ = destino_ = -1;
            if (desde >= 0 && hasta >= 0) {
                redraw();
                if (alReordenar) alReordenar(desde, hasta > desde ? hasta - 1 : hasta);
            }
            return 1;
        }
        case FL_MOUSEWHEEL:
            desplazamiento_ += Fl::event_dy() * altoItem() / 2;
            actualizarBarra();
            redraw();
            return 1;
    }
    return Fl_Widget::handle(e);
}

// ---- EntradaCaja ------------------------------------------------------------------------

EntradaCaja::EntradaCaja(int x, int y, int w, int h, Fl_Text_Buffer* texto, Fl_Text_Buffer* estilos)
    : Fl_Text_Editor(x, y, w, h), texto_(texto), estilos_(estilos) {
    buffer(texto_);
    texto_->add_modify_callback(cb_modificado, this);
    wrap_mode(Fl_Text_Display::WRAP_AT_BOUNDS, 0);
    scrollbar_width(10);
    color(FL_WHITE);          // como la diapositiva, aunque haya alto contraste
    cursor_color(FL_BLACK);
}

void EntradaCaja::cb_modificado(int pos, int nInserted, int nDeleted, int, const char*, void* v) {
    EntradaCaja* e = static_cast<EntradaCaja*>(v);
    if (e->cargando_ || (!nInserted && !nDeleted)) return;
    if (nDeleted) e->estilos_->remove(pos, pos + nDeleted);
    if (nInserted) {
        int bits = e->pendientes_;
        if (bits < 0) bits = pos > 0 ? (e->estilos_->byte_at(pos - 1) - Caja::ESTILO_BASE) & 7 : 0;
        e->pendientes_ = -1;
        e->estilos_->insert(pos, std::string(static_cast<size_t>(nInserted), static_cast<char>(Caja::ESTILO_BASE + bits)).c_str());
    }
}

void EntradaCaja::cargar(const Caja& c, int px) {
    for (int i = 0; i < 8; i++) {
        tabla_[i].color = FL_BLACK;
        tabla_[i].font = FL_HELVETICA + ((i & Caja::NEGRITA) ? 1 : 0) + ((i & Caja::CURSIVA) ? 2 : 0);
        tabla_[i].size = px;
        tabla_[i].attr = (i & Caja::SUBRAYADO) ? Fl_Text_Display::ATTR_UNDERLINE : 0;
        tabla_[i].bgcolor = FL_WHITE;
    }
    std::string est(c.texto.size(), Caja::ESTILO_BASE);
    for (size_t i = 0; i < est.size(); i++)
        est[i] = static_cast<char>(Caja::ESTILO_BASE + (c.bits(i) | (c.negrita ? Caja::NEGRITA : 0)));
    cargando_ = true;
    texto_->text(c.texto.c_str());
    estilos_->text(est.c_str());
    cargando_ = false;
    pendientes_ = c.negrita && c.texto.empty() ? Caja::NEGRITA : -1;
    highlight_data(estilos_, tabla_, 8, 0, nullptr, nullptr);
    textfont(c.negrita ? FL_HELVETICA_BOLD : FL_HELVETICA);
    textsize(px);
    insert_position(texto_->length());
}

void EntradaCaja::leer(std::string& texto, std::string& estilos) const {
    char* t = texto_->text();
    char* e = estilos_->text();
    texto = t;
    estilos = e;
    free(t);
    free(e);
}

void EntradaCaja::vaciar() {
    int b = texto_->length() > 0 ? (estilos_->byte_at(0) - Caja::ESTILO_BASE) & 7 : -1;
    texto_->text("");
    estilos_->text("");
    pendientes_ = b;   // lo que se escriba encima conserva el formato que habia
}

void EntradaCaja::alternar(int bit) {
    int ini, fin;
    if (!texto_->selection_position(&ini, &fin) || ini == fin) {
        int pos = insert_position();
        int actual = pendientes_ >= 0 ? pendientes_ : (pos > 0 ? (estilos_->byte_at(pos - 1) - Caja::ESTILO_BASE) & 7 : 0);
        pendientes_ = actual ^ bit;
        return;
    }
    bool todos = true;
    for (int i = ini; i < fin; i++)
        if (texto_->byte_at(i) != '\n' && !(((estilos_->byte_at(i) - Caja::ESTILO_BASE) & 7) & bit)) { todos = false; break; }
    std::string nuevo;
    for (int i = ini; i < fin; i++) {
        int b = (estilos_->byte_at(i) - Caja::ESTILO_BASE) & 7;
        nuevo += static_cast<char>(Caja::ESTILO_BASE + (todos ? (b & ~bit) : (b | bit)));
    }
    estilos_->replace(ini, fin, nuevo.c_str());
    redisplay_range(ini, fin);
    redraw();
}

int EntradaCaja::handle(int e) {
    if (e == FL_KEYBOARD && Fl::event_key() == FL_Escape) {
        if (alTerminar) alTerminar();
        return 1;
    }
    if (e == FL_UNFOCUS) {
        int r = Fl_Text_Editor::handle(e);
        if (alTerminar) alTerminar();
        return r;
    }
    return Fl_Text_Editor::handle(e);
}

// ---- VistaDiapo ----------------------------------------------------------------------------

VistaDiapo::VistaDiapo(int x, int y, int w, int h, EditorPresenta* ed) : Fl_Widget(x, y, w, h), ed_(ed) {}

void VistaDiapo::areaDiapo(int& x, int& y, int& w, int& h) const {
    Dibujante::ajustar(this->x() + 16, this->y() + 16, this->w() - 32, this->h() - 32, x, y, w, h);
}

double VistaDiapo::escala() const {
    int x, y, w, h;
    areaDiapo(x, y, w, h);
    return static_cast<double>(w) / Presentacion::ANCHO;
}

void VistaDiapo::rectPantalla(const Caja& c, int& x, int& y, int& w, int& h) const {
    int ax, ay, aw, ah;
    areaDiapo(ax, ay, aw, ah);
    double e = escala();
    x = ax + static_cast<int>(std::lround(c.x * e));
    y = ay + static_cast<int>(std::lround(c.y * e));
    w = static_cast<int>(std::lround(c.w * e));
    h = static_cast<int>(std::lround(c.h * e));
}

void VistaDiapo::draw() {
    fl_color(fl_rgb_color(160, 160, 160));
    fl_rectf(x(), y(), w(), h());
    int ax, ay, aw, ah;
    areaDiapo(ax, ay, aw, ah);
    fl_color(fl_rgb_color(110, 110, 110));
    fl_rectf(ax + 4, ay + 4, aw, ah);   // sombra
    fl_push_clip(ax, ay, aw, ah);
    ed_->dib_.dibujar(ed_->diapo(), ax, ay, aw, ah, true);
    fl_pop_clip();
    const auto& cajas = ed_->diapo().cajas;
    if (seleccion >= 0 && seleccion < static_cast<int>(cajas.size())) {
        int cx, cy, cw, ch;
        rectPantalla(cajas[seleccion], cx, cy, cw, ch);
        fl_color(FL_SELECTION_COLOR);
        fl_rect(cx - 1, cy - 1, cw + 2, ch + 2);
        fl_rect(cx - 2, cy - 2, cw + 4, ch + 4);
        fl_rectf(cx + cw - ASA / 2, cy + ch - ASA / 2, ASA, ASA);
    }
}

int VistaDiapo::cuadroEn(int ex, int ey) const {
    const auto& cajas = ed_->diapo().cajas;
    for (int i = static_cast<int>(cajas.size()) - 1; i >= 0; i--) {   // el de arriba primero
        int x, y, w, h;
        rectPantalla(cajas[i], x, y, w, h);
        if (ex >= x && ex < x + w && ey >= y && ey < y + h) return i;
    }
    return -1;
}

bool VistaDiapo::sobreAsa(int ex, int ey) const {
    const auto& cajas = ed_->diapo().cajas;
    if (seleccion < 0 || seleccion >= static_cast<int>(cajas.size())) return false;
    int x, y, w, h;
    rectPantalla(cajas[seleccion], x, y, w, h);
    return std::abs(ex - (x + w)) <= ASA && std::abs(ey - (y + h)) <= ASA;
}

int VistaDiapo::handle(int e) {
    auto& cajas = ed_->diapo().cajas;
    switch (e) {
        case FL_FOCUS:
        case FL_UNFOCUS:
            return 1;
        case FL_ENTER:
            return 1;
        case FL_MOVE:
            fl_cursor(sobreAsa(Fl::event_x(), Fl::event_y()) ? FL_CURSOR_NWSE
                      : (cuadroEn(Fl::event_x(), Fl::event_y()) >= 0 ? FL_CURSOR_MOVE : FL_CURSOR_DEFAULT));
            return 1;
        case FL_LEAVE:
            fl_cursor(FL_CURSOR_DEFAULT);
            return 1;
        case FL_PUSH: {
            Fl::focus(this);
            ed_->terminarEdicion();
            int ex = Fl::event_x(), ey = Fl::event_y();
            if (sobreAsa(ex, ey)) arrastre_ = REDIMENSIONAR;
            else {
                seleccion = cuadroEn(ex, ey);
                arrastre_ = seleccion >= 0 ? MOVER : NADA;
            }
            if (seleccion >= 0) {
                original_ = cajas[seleccion];
                if (Fl::event_clicks() > 0 && cajas[seleccion].tipo == Caja::TEXTO) {
                    arrastre_ = NADA;
                    ed_->editarTexto(seleccion);
                    return 1;
                }
                if (Fl::event_clicks() > 0 && cajas[seleccion].tipo == Caja::IMAGEN) {
                    arrastre_ = NADA;
                    ed_->insertarImagen();
                    return 1;
                }
            }
            ox_ = ex;
            oy_ = ey;
            huboCambio_ = false;
            redraw();
            return 1;
        }
        case FL_DRAG: {
            if (arrastre_ == NADA || seleccion < 0) return 1;
            double es = escala();
            int dx = static_cast<int>(std::lround((Fl::event_x() - ox_) / es));
            int dy = static_cast<int>(std::lround((Fl::event_y() - oy_) / es));
            if (!huboCambio_ && std::abs(Fl::event_x() - ox_) + std::abs(Fl::event_y() - oy_) < 3) return 1;
            if (!huboCambio_) {
                // el estado para deshacer se guarda una vez, con el cuadro como estaba
                Caja ahora = cajas[seleccion];
                cajas[seleccion] = original_;
                ed_->guardarEstado();
                cajas[seleccion] = ahora;
                huboCambio_ = true;
            }
            Caja& c = cajas[seleccion];
            if (arrastre_ == MOVER) {
                c.x = std::max(-original_.w / 2, std::min(Presentacion::ANCHO - original_.w / 2, original_.x + dx));
                c.y = std::max(-original_.h / 2, std::min(Presentacion::ALTO - original_.h / 2, original_.y + dy));
            } else {
                c.w = std::max(40, original_.w + dx);
                c.h = std::max(30, original_.h + dy);
            }
            redraw();
            return 1;
        }
        case FL_RELEASE:
            if (huboCambio_) ed_->cambio();
            arrastre_ = NADA;
            return 1;
        case FL_KEYBOARD: {
            if (Fl::event_state(FL_CTRL | FL_ALT | FL_META)) return 0;
            int k = Fl::event_key();
            if (seleccion >= 0 && (k == FL_Delete || k == FL_BackSpace)) { ed_->eliminarCuadro(); return 1; }
            if (seleccion >= 0 && (k == FL_Enter || k == FL_F + 2) && cajas[seleccion].tipo == Caja::TEXTO) {
                ed_->editarTexto(seleccion);
                return 1;
            }
            if (k == FL_Escape) { seleccion = -1; redraw(); return 1; }
            if (k == FL_Tab && !cajas.empty()) {   // pasar de un cuadro a otro con el teclado
                seleccion = (seleccion + 1) % static_cast<int>(cajas.size());
                redraw();
                return 1;
            }
            if (seleccion >= 0 && (k == FL_Left || k == FL_Right || k == FL_Up || k == FL_Down)) {
                int paso = Fl::event_shift() ? 50 : 10;
                ed_->guardarEstado();
                Caja& c = cajas[seleccion];
                if (k == FL_Left) c.x -= paso;
                if (k == FL_Right) c.x += paso;
                if (k == FL_Up) c.y -= paso;
                if (k == FL_Down) c.y += paso;
                ed_->cambio();
                return 1;
            }
            if (k == FL_Page_Down || (seleccion < 0 && k == FL_Down)) { ed_->ir(ed_->actual_ + 1); return 1; }
            if (k == FL_Page_Up || (seleccion < 0 && k == FL_Up)) { ed_->ir(ed_->actual_ - 1); return 1; }
            // una tecla imprimible sobre un cuadro de texto elegido empieza a escribir en el
            const char* t = Fl::event_text();
            if (seleccion >= 0 && cajas[seleccion].tipo == Caja::TEXTO && Fl::event_length() > 0 &&
                static_cast<unsigned char>(t[0]) >= 32 && t[0] != 127) {
                ed_->editarTexto(seleccion);
                ed_->entrada_->vaciar();
                return ed_->entrada_->handle(FL_KEYBOARD);
            }
            return 0;
        }
    }
    return Fl_Widget::handle(e);
}

// ---- Modo presentacion ------------------------------------------------------------------------

namespace {

// Ventana a pantalla completa. La diapositiva siguiente se dibuja de antemano en
// una imagen, asi el cambio es inmediato aunque tenga fotos.
class Pantalla : public Fl_Double_Window {
public:
    Pantalla(Presentacion* p, int inicio)
        : Fl_Double_Window(0, 0, Fl::w(), Fl::h(), "Presentación"), p_(p), dib_(p), actual_(inicio) {
        color(FL_BLACK);
        end();
    }
    ~Pantalla() override { Fl::remove_timeout(cb_preparar, this); }

    void draw() override {
        fl_color(FL_BLACK);
        fl_rectf(0, 0, w(), h());
        int x, y, ww, hh;
        Dibujante::ajustar(0, 0, w(), h(), x, y, ww, hh);
        if (listo_ && listoIndice_ == actual_ && listoW_ == ww) listo_->draw(x, y);
        else dib_.dibujar(p_->diapositivas[actual_], x, y, ww, hh);
        // preparar la siguiente cuando no haya nada que hacer
        Fl::remove_timeout(cb_preparar, this);
        Fl::add_timeout(0.05, cb_preparar, this);
    }

    int handle(int e) override {
        int n = static_cast<int>(p_->diapositivas.size());
        if (e == FL_FOCUS || e == FL_UNFOCUS) return 1;   // acepta el foco: las teclas vienen aqui
        if (e == FL_KEYBOARD) {
            switch (Fl::event_key()) {
                case FL_Escape: hide(); return 1;
                case FL_Right: case FL_Down: case FL_Page_Down: case ' ': case FL_Enter:
                    if (actual_ + 1 < n) ir(actual_ + 1); else hide();
                    return 1;
                case FL_Left: case FL_Up: case FL_Page_Up: case FL_BackSpace:
                    if (actual_ > 0) ir(actual_ - 1);
                    return 1;
                case FL_Home: ir(0); return 1;
                case FL_End: ir(n - 1); return 1;
            }
            return 1;
        }
        if (e == FL_PUSH) {
            if (Fl::event_button() == 3) { if (actual_ > 0) ir(actual_ - 1); }
            else if (actual_ + 1 < n) ir(actual_ + 1);
            else hide();
            return 1;
        }
        return Fl_Double_Window::handle(e);
    }

private:
    Presentacion* p_;
    Dibujante dib_;
    int actual_;
    std::unique_ptr<Fl_RGB_Image> listo_;   // la siguiente, ya dibujada
    int listoIndice_ = -1, listoW_ = 0;

    void ir(int i) { actual_ = i; redraw(); }

    static void cb_preparar(void* v) {
        Pantalla* p = static_cast<Pantalla*>(v);
        int sig = p->actual_ + 1;
        if (sig >= static_cast<int>(p->p_->diapositivas.size()) || p->listoIndice_ == sig) return;
        int x, y, ww, hh;
        Dibujante::ajustar(0, 0, p->w(), p->h(), x, y, ww, hh);
        Fl_Image_Surface sup(ww, hh);
        Fl_Surface_Device::push_current(&sup);
        p->dib_.dibujar(p->p_->diapositivas[sig], 0, 0, ww, hh);
        Fl_Surface_Device::pop_current();
        p->listo_.reset(sup.image());
        p->listoIndice_ = sig;
        p->listoW_ = ww;
    }
};

void paginasPdf(const Presentacion& p, Fl_Paged_Device& dev) {
    Dibujante dib(&p);
    for (const Diapositiva& d : p.diapositivas) {
        dev.begin_page();
        int w, h;
        dev.printable_rect(&w, &h);
        int x, y, ww, hh;
        Dibujante::ajustar(0, 0, w, h, x, y, ww, hh);
        dib.dibujar(d, x, y, ww, hh);
        fl_color(FL_LIGHT2);
        fl_rect(x, y, ww, hh);
        dev.end_page();
    }
}

}  // namespace

// ---- EditorPresenta -------------------------------------------------------------------------

namespace {

// Una imagen PNG o JPEG en memoria que pasa de 1366 x 768 se reduce, en el mismo
// formato (asi su nombre, que lleva la extension, sigue valiendo). Para las que
// vienen de otro programa (PPTX): al insertarlas ya se reducen.
bool reducirEnMemoria(std::string& bytes, const std::string& ext) {
    int w, h;
    std::string err;
    if (!imagen_info::dimensiones(bytes, w, h) || !imagen_info::aceptable(bytes, err)) return false;
    if (w <= MAX_ANCHO_IMAGEN && h <= MAX_ALTO_IMAGEN) return false;
    const unsigned char* d = reinterpret_cast<const unsigned char*>(bytes.data());
    std::unique_ptr<Fl_RGB_Image> img;
    if (ext == "png") img.reset(new Fl_PNG_Image(nullptr, d, static_cast<int>(bytes.size())));
    else if (ext == "jpg") img.reset(new Fl_JPEG_Image(nullptr, d));
    if (!img || img->fail() || img->w() <= 0) return false;
    double f = std::min(static_cast<double>(MAX_ANCHO_IMAGEN) / w, static_cast<double>(MAX_ALTO_IMAGEN) / h);
    Fl_RGB_Image::RGB_scaling(FL_RGB_SCALING_BILINEAR);
    std::unique_ptr<Fl_Image> chica(img->copy(std::max(1, static_cast<int>(w * f)), std::max(1, static_cast<int>(h * f))));
    Fl_RGB_Image* rgb = dynamic_cast<Fl_RGB_Image*>(chica.get());
    if (!rgb) return false;
    std::string nuevos;
    if (ext == "jpg") {
        const unsigned char* px = reinterpret_cast<const unsigned char*>(rgb->data()[0]);
        if (!jpeg::codificar(px, rgb->w(), rgb->h(), rgb->d(), rgb->ld(), 85, nuevos)) return false;
    } else {
        std::string tmp = archivo::dirDatos() + "/imagen-" + std::to_string(plataforma::pid()) + ".png";
        archivo::crearDirectorios(archivo::dirDatos());
        if (fl_write_png(tmp.c_str(), rgb) == 0) archivo::leer(tmp, nuevos);
        archivo::borrar(tmp);
    }
    if (nuevos.empty()) return false;
    bytes.swap(nuevos);
    return true;
}

}  // namespace

void EditorPresenta::reducirImagenes(Presentacion& p) {
    for (auto& kv : p.imagenes) reducirEnMemoria(kv.second, archivo::extension(kv.first));
}

EditorPresenta::EditorPresenta(int w, int h, const char* titulo) : dib_(&p_) {
    fl_register_images();
    window_ = new Fl_Double_Window(w, h);
    menu_ = new Fl_Menu_Bar(0, 0, w, ALTO_MENU);
    miniaturas_ = new Miniaturas(0, ALTO_MENU, ANCHO_MINIATURAS - 14, h - ALTO_MENU, &p_, &dib_);
    miniaturas_->barra = new Fl_Scrollbar(ANCHO_MINIATURAS - 14, ALTO_MENU, 14, h - ALTO_MENU);
    miniaturas_->barra->type(FL_VERTICAL);
    vista_ = new VistaDiapo(ANCHO_MINIATURAS, ALTO_MENU, w - ANCHO_MINIATURAS, h - ALTO_MENU - ALTO_NOTAS, this);
    Fl_Box* rotulo = new Fl_Box(ANCHO_MINIATURAS, h - ALTO_NOTAS, w - ANCHO_MINIATURAS, 18, "Notas del orador (no se ven al presentar):");
    rotulo->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    rotulo->labelsize(12);
    notas_ = new Fl_Multiline_Input(ANCHO_MINIATURAS, h - ALTO_NOTAS + 18, w - ANCHO_MINIATURAS, ALTO_NOTAS - 18);
    notas_->wrap(1);
    notas_->textsize(13);
    notas_->when(FL_WHEN_CHANGED);
    notas_->callback([](Fl_Widget*, void* v) { deMenu(v)->notasCambiaron(); }, this);
    textoCaja_ = new Fl_Text_Buffer();
    estilosCaja_ = new Fl_Text_Buffer();
    entrada_ = new EntradaCaja(0, 0, 10, 10, textoCaja_, estilosCaja_);
    entrada_->hide();
    window_->resizable(vista_);
    window_->end();
    window_->size_range(640, 400);

    // la barra de desplazamiento de las miniaturas: se lee su valor al dibujar
    miniaturas_->barra->callback([](Fl_Widget* w, void* v) {
        static_cast<Miniaturas*>(v)->desplazar(static_cast<Fl_Scrollbar*>(w)->value());
    }, miniaturas_);
    miniaturas_->alElegir = [this](int i) { ir(i); };
    miniaturas_->alReordenar = [this](int desde, int hasta) { moverDiapositivaA(desde, hasta); };
    entrada_->alTerminar = [this]() { terminarEdicion(); };

    auto cargar = [this](const std::string& ruta, std::string& err) {
        if (!formatos::abrirOdp(ruta, p_, err)) return false;
        documentoNuevo();
        return true;
    };
    auto guardar = [this](const std::string& ruta, std::string& err) {
        Presentacion copia = p_;
        copia.limpiarImagenes();   // las que se borraron (y quedaron para deshacer) no se guardan
        return formatos::guardarOdp(copia, ruta, err);
    };
    auto cargarPptx = [this](const std::string& ruta, std::string& err) {
        std::string aviso;
        if (!formatos::abrirPptx(ruta, p_, err, aviso)) return false;
        reducirImagenes(p_);
        documentoNuevo();
        err = aviso;   // GestorArchivo lo muestra al terminar de abrir
        return true;
    };
    std::vector<FormatoArchivo> formatos = {{"Presentación ODF", "odp", cargar, guardar},
                                            {"Presentación de PowerPoint", "pptx", cargarPptx, nullptr}};
    gestor_.reset(new GestorArchivo(window_, titulo, "presenta", formatos, [this]() {
        p_.vaciar();
        documentoNuevo();
    }));
    gestor_->antesDeGuardar([this]() { terminarEdicion(); });
    construirMenu();
    documentoNuevo();
}

EditorPresenta::~EditorPresenta() {
    delete window_;   // la entrada se desengancha de sus buffers
    delete textoCaja_;
    delete estilosCaja_;
}

void EditorPresenta::construirMenu() {
    gestor_->agregarMenuArchivo(menu_);
    menu_->add("Archivo/Exportar a PDF...", 0, [](Fl_Widget*, void* v) { deMenu(v)->exportarPdf(); }, this, FL_MENU_DIVIDER);
    gestor_->agregarSalir(menu_);

    menu_->add("Editar/Deshacer", FL_COMMAND + 'z', [](Fl_Widget*, void* v) { deMenu(v)->deshacer(); }, this);
    menu_->add("Editar/Rehacer", FL_COMMAND + 'y', [](Fl_Widget*, void* v) { deMenu(v)->rehacer(); }, this, FL_MENU_DIVIDER);
    menu_->add("Editar/Rehacer (Ctrl+Shift+Z)", FL_COMMAND + FL_SHIFT + 'z', [](Fl_Widget*, void* v) { deMenu(v)->rehacer(); }, this, FL_MENU_INVISIBLE);   // el otro atajo comun
    menu_->add("Editar/Eliminar cuadro", 0, [](Fl_Widget*, void* v) { deMenu(v)->eliminarCuadro(); }, this);

    menu_->add("Diapositiva/Nueva: título y viñetas", FL_COMMAND + 'm', [](Fl_Widget*, void* v) { deMenu(v)->nuevaDiapositiva(Presentacion::TITULO_Y_VINETAS); }, this);
    menu_->add("Diapositiva/Nueva: solo título", 0, [](Fl_Widget*, void* v) { deMenu(v)->nuevaDiapositiva(Presentacion::SOLO_TITULO); }, this);
    menu_->add("Diapositiva/Nueva: título e imagen", 0, [](Fl_Widget*, void* v) { deMenu(v)->nuevaDiapositiva(Presentacion::TITULO_E_IMAGEN); }, this);
    menu_->add("Diapositiva/Nueva: dos columnas", 0, [](Fl_Widget*, void* v) { deMenu(v)->nuevaDiapositiva(Presentacion::DOS_COLUMNAS); }, this);
    menu_->add("Diapositiva/Nueva: vacía", 0, [](Fl_Widget*, void* v) { deMenu(v)->nuevaDiapositiva(Presentacion::VACIA); }, this, FL_MENU_DIVIDER);
    menu_->add("Diapositiva/Duplicar", FL_COMMAND + FL_SHIFT + 'd', [](Fl_Widget*, void* v) { deMenu(v)->duplicar(); }, this);
    menu_->add("Diapositiva/Eliminar", 0, [](Fl_Widget*, void* v) { deMenu(v)->eliminarDiapositiva(); }, this, FL_MENU_DIVIDER);
    menu_->add("Diapositiva/Mover arriba", FL_COMMAND + FL_SHIFT + FL_Up, [](Fl_Widget*, void* v) { deMenu(v)->moverDiapositiva(-1); }, this);
    menu_->add("Diapositiva/Mover abajo", FL_COMMAND + FL_SHIFT + FL_Down, [](Fl_Widget*, void* v) { deMenu(v)->moverDiapositiva(1); }, this, FL_MENU_DIVIDER);
    menu_->add("Diapositiva/Tema...", 0, [](Fl_Widget*, void* v) { deMenu(v)->elegirTema(); }, this);
    menu_->add("Diapositiva/Color de fondo...", 0, [](Fl_Widget*, void* v) { deMenu(v)->colorDeFondo(); }, this);

    menu_->add("Insertar/Cuadro de texto", FL_COMMAND + FL_SHIFT + 't', [](Fl_Widget*, void* v) { deMenu(v)->insertarTexto(); }, this);
    menu_->add("Insertar/Imagen...", FL_COMMAND + FL_SHIFT + 'i', [](Fl_Widget*, void* v) { deMenu(v)->insertarImagen(); }, this);

    menu_->add("Formato/Letra más grande", FL_COMMAND + ']', [](Fl_Widget*, void* v) { deMenu(v)->tamanoLetra(1); }, this);
    menu_->add("Formato/Letra más chica", FL_COMMAND + '[', [](Fl_Widget*, void* v) { deMenu(v)->tamanoLetra(-1); }, this);
    menu_->add("Formato/Negrita", FL_COMMAND + 'b', [](Fl_Widget*, void* v) { deMenu(v)->formatoTexto(Caja::NEGRITA); }, this);
    menu_->add("Formato/Cursiva", FL_COMMAND + 'i', [](Fl_Widget*, void* v) { deMenu(v)->formatoTexto(Caja::CURSIVA); }, this);
    menu_->add("Formato/Subrayado", FL_COMMAND + 'u', [](Fl_Widget*, void* v) { deMenu(v)->formatoTexto(Caja::SUBRAYADO); }, this);
    menu_->add("Formato/Viñetas", FL_COMMAND + 'l', [](Fl_Widget*, void* v) { deMenu(v)->alternar(&Caja::vinetas); }, this);
    menu_->add("Formato/Centrar", FL_COMMAND + 'e', [](Fl_Widget*, void* v) { deMenu(v)->alternarCentro(); }, this, FL_MENU_DIVIDER);
    menu_->add("Formato/Color de letra...", 0, [](Fl_Widget*, void* v) { deMenu(v)->colorDeLetra(); }, this);

    menu_->add("Presentación/Desde el principio", FL_F + 5, [](Fl_Widget*, void* v) { deMenu(v)->presentar(true); }, this);
    menu_->add("Presentación/Desde esta diapositiva", FL_SHIFT + FL_F + 5, [](Fl_Widget*, void* v) { deMenu(v)->presentar(false); }, this);
}

void EditorPresenta::mostrar() {
    estilo_visual::ajustarVentana(window_);
    window_->show();
    vista_->take_focus();
}

void EditorPresenta::documentoNuevo() {
    editando_ = -1;
    entrada_->hide();
    dib_.olvidar();
    deshacer_.clear();
    rehacer_.clear();
    deshacerActual_.clear();
    rehacerActual_.clear();
    actual_ = 0;
    notas_->value(diapo().notas.c_str());
    notasEnCurso_ = false;
    vista_->seleccion = -1;
    miniaturas_->actual = 0;
    miniaturas_->invalidar(-1);
    vista_->redraw();
}

void EditorPresenta::ir(int i) {
    terminarEdicion();
    i = std::max(0, std::min(i, static_cast<int>(p_.diapositivas.size()) - 1));
    actual_ = i;
    if (diapo().notas != notas_->value()) notas_->value(diapo().notas.c_str());
    notasEnCurso_ = false;
    vista_->seleccion = -1;
    miniaturas_->actual = i;
    miniaturas_->asegurarVisible(i);
    vista_->redraw();
}

void EditorPresenta::cambio() {
    gestor_->marcarModificado();
    miniaturas_->invalidar(actual_);
    vista_->redraw();
}

void EditorPresenta::guardarEstado() {
    notasEnCurso_ = false;
    deshacer_.push_back(p_.diapositivas);
    deshacerActual_.push_back(actual_);
    if (deshacer_.size() > MAX_DESHACER) {
        deshacer_.erase(deshacer_.begin());
        deshacerActual_.erase(deshacerActual_.begin());
    }
    rehacer_.clear();
    rehacerActual_.clear();
}

void EditorPresenta::deshacer() {
    terminarEdicion();
    if (deshacer_.empty()) return;
    rehacer_.push_back(p_.diapositivas);
    rehacerActual_.push_back(actual_);
    p_.diapositivas = std::move(deshacer_.back());
    deshacer_.pop_back();
    int a = deshacerActual_.back();
    deshacerActual_.pop_back();
    miniaturas_->invalidar(-1);
    gestor_->marcarModificado();
    ir(a);
}

void EditorPresenta::rehacer() {
    terminarEdicion();
    if (rehacer_.empty()) return;
    deshacer_.push_back(p_.diapositivas);
    deshacerActual_.push_back(actual_);
    p_.diapositivas = std::move(rehacer_.back());
    rehacer_.pop_back();
    int a = rehacerActual_.back();
    rehacerActual_.pop_back();
    miniaturas_->invalidar(-1);
    gestor_->marcarModificado();
    ir(a);
}

// ---- diapositivas -------------------------------------------------------------------------------

void EditorPresenta::nuevaDiapositiva(Presentacion::Plantilla pl) {
    terminarEdicion();
    guardarEstado();
    Diapositiva d = Presentacion::dePlantilla(pl);
    Presentacion::copiarAspecto(diapo(), d);   // los colores (el tema) de la actual
    p_.diapositivas.insert(p_.diapositivas.begin() + actual_ + 1, d);
    miniaturas_->invalidar(-1);
    gestor_->marcarModificado();
    ir(actual_ + 1);
}

void EditorPresenta::duplicar() {
    terminarEdicion();
    guardarEstado();
    p_.diapositivas.insert(p_.diapositivas.begin() + actual_ + 1, diapo());
    miniaturas_->invalidar(-1);
    gestor_->marcarModificado();
    ir(actual_ + 1);
}

void EditorPresenta::eliminarDiapositiva() {
    terminarEdicion();
    guardarEstado();
    p_.diapositivas.erase(p_.diapositivas.begin() + actual_);
    if (p_.diapositivas.empty()) p_.diapositivas.push_back(Presentacion::dePlantilla(Presentacion::VACIA));
    miniaturas_->invalidar(-1);
    gestor_->marcarModificado();
    ir(std::min(actual_, static_cast<int>(p_.diapositivas.size()) - 1));
}

void EditorPresenta::moverDiapositiva(int delta) {
    int destino = actual_ + delta;
    if (destino < 0 || destino >= static_cast<int>(p_.diapositivas.size())) return;
    terminarEdicion();
    guardarEstado();
    std::swap(p_.diapositivas[actual_], p_.diapositivas[destino]);
    miniaturas_->invalidar(-1);
    gestor_->marcarModificado();
    ir(destino);
}

void EditorPresenta::moverDiapositivaA(int desde, int hasta) {
    int n = static_cast<int>(p_.diapositivas.size());
    if (desde < 0 || desde >= n || hasta < 0 || hasta >= n || desde == hasta) return;
    terminarEdicion();
    guardarEstado();
    Diapositiva d = std::move(p_.diapositivas[desde]);
    p_.diapositivas.erase(p_.diapositivas.begin() + desde);
    p_.diapositivas.insert(p_.diapositivas.begin() + hasta, std::move(d));
    miniaturas_->invalidar(-1);
    gestor_->marcarModificado();
    ir(hasta);
}

namespace {
// Abre el selector de color de FLTK con "inicial" (0xRRGGBB). Falso si se cancela.
bool elegirColor(const char* titulo, long inicial, long& elegido) {
    uchar r = static_cast<uchar>((inicial >> 16) & 0xff), g = static_cast<uchar>((inicial >> 8) & 0xff),
          b = static_cast<uchar>(inicial & 0xff);
    if (!fl_color_chooser(titulo, r, g, b, 1)) return false;
    elegido = (static_cast<long>(r) << 16) | (static_cast<long>(g) << 8) | b;
    return true;
}
}  // namespace

void EditorPresenta::colorDeFondo() {
    terminarEdicion();
    long c;
    if (!elegirColor("Color de fondo", diapo().fondo == Caja::SIN_COLOR ? 0xffffff : diapo().fondo, c)) return;
    if (c == 0xffffff) c = Caja::SIN_COLOR;   // blanco: el de siempre
    int r = p_.diapositivas.size() > 1 ? fl_choice("¿Usar este fondo en todas las diapositivas?", "Solo en esta", "En todas", nullptr) : 0;
    guardarEstado();
    if (r == 1) {
        for (Diapositiva& d : p_.diapositivas) d.fondo = c;
        miniaturas_->invalidar(-1);
    } else diapo().fondo = c;
    cambio();
}

void EditorPresenta::colorDeLetra() {
    terminarEdicion();
    int s = vista_->seleccion;
    if (s < 0 || s >= static_cast<int>(diapo().cajas.size()) || diapo().cajas[s].tipo != Caja::TEXTO) {
        fl_message("Elige primero un cuadro de texto.");
        return;
    }
    long c;
    long actual = diapo().cajas[s].color;
    if (!elegirColor("Color de letra", actual == Caja::SIN_COLOR ? 0 : actual, c)) return;
    guardarEstado();
    diapo().cajas[s].color = c == 0 ? Caja::SIN_COLOR : c;   // negro: el de siempre
    cambio();
}

void EditorPresenta::notasCambiaron() {
    // lo escrito de corrido en las notas se deshace de una vez
    if (!notasEnCurso_) {
        guardarEstado();
        notasEnCurso_ = true;
    }
    diapo().notas = notas_->value();
    gestor_->marcarModificado();
}

// ---- cuadros ------------------------------------------------------------------------------------

void EditorPresenta::insertarTexto() {
    terminarEdicion();
    guardarEstado();
    Caja c;
    c.x = 300; c.y = 350; c.w = 1000; c.h = 200;
    c.tamano = 40;
    diapo().cajas.push_back(c);
    vista_->seleccion = static_cast<int>(diapo().cajas.size()) - 1;
    cambio();
    editarTexto(vista_->seleccion);
}

void EditorPresenta::insertarImagen() {
    terminarEdicion();
    Config& cfg = Config::global();
    std::string dir = cfg.texto("general.ultimo_dir", "");
    Fl_File_Chooser fc(dir.c_str(), "Imágenes (*.{png,jpg,jpeg,gif,bmp})\tTodos los archivos (*)", Fl_File_Chooser::SINGLE, "Insertar imagen");
    fc.preview(0);
    fc.show();
    while (fc.shown()) Fl::wait();
    if (!fc.value()) return;
    std::string ruta = fc.value();
    cfg.poner("general.ultimo_dir", archivo::directorio(ruta));

    {
        // mirar el tamaño antes de decodificar: una imagen de 20000 x 20000 son 1.6 GB
        std::string cabecera, error;
        int w, h;
        if (archivo::leer(ruta, cabecera) && imagen_info::dimensiones(cabecera, w, h) &&
            !imagen_info::aceptable(cabecera, error)) {
            fl_alert("%s", error.c_str());
            return;
        }
    }
    Fl_Shared_Image* img = Fl_Shared_Image::get(ruta.c_str());
    if (!img || img->w() <= 0) {
        if (img) img->release();
        fl_alert("No se pudo leer la imagen (formatos: PNG, JPEG, GIF, BMP).");
        return;
    }
    int iw = img->w(), ih = img->h();
    std::string ext = archivo::extension(ruta), bytes;
    // Se guarda reducida: una foto de 12 megapixeles en un equipo con 2 GB es
    // mucha memoria, y en pantalla nunca se ve a mas de 1366 x 768.
    bool reducir = iw > MAX_ANCHO_IMAGEN || ih > MAX_ALTO_IMAGEN;
    if (!reducir && (ext == "png" || ext == "jpg" || ext == "jpeg")) {
        archivo::leer(ruta, bytes);
        if (ext == "jpeg") ext = "jpg";
    } else {
        double f = std::min(1.0, std::min(static_cast<double>(MAX_ANCHO_IMAGEN) / iw, static_cast<double>(MAX_ALTO_IMAGEN) / ih));
        int nw = std::max(1, static_cast<int>(iw * f)), nh = std::max(1, static_cast<int>(ih * f));
        Fl_RGB_Image::RGB_scaling(FL_RGB_SCALING_BILINEAR);
        // la copia de un Fl_Shared_Image es otro Fl_Shared_Image: se copia la imagen de adentro
        const Fl_RGB_Image* base = dynamic_cast<const Fl_RGB_Image*>(img->image());
        Fl_Image* chica = base ? base->copy(nw, nh) : nullptr;
        Fl_RGB_Image* rgb = dynamic_cast<Fl_RGB_Image*>(chica);
        // Las fotos (JPEG) se quedan en JPEG: en PNG pesan de 3 a 5 veces mas. Lo
        // demas va en PNG, que no pierde la transparencia ni el texto nitido.
        bool foto = ext == "jpg" || ext == "jpeg";
        if (rgb && foto) {
            const unsigned char* px = reinterpret_cast<const unsigned char*>(rgb->data()[0]);
            if (jpeg::codificar(px, rgb->w(), rgb->h(), rgb->d(), rgb->ld(), 85, bytes)) ext = "jpg";
        }
        if (bytes.empty()) {
            std::string tmp = archivo::dirDatos() + "/imagen-" + std::to_string(plataforma::pid()) + ".png";
            archivo::crearDirectorios(archivo::dirDatos());
            if (rgb && fl_write_png(tmp.c_str(), rgb) == 0) archivo::leer(tmp, bytes);
            archivo::borrar(tmp);
            ext = "png";
        }
        delete chica;
        iw = nw; ih = nh;
    }
    img->release();
    if (bytes.empty()) { fl_alert("No se pudo preparar la imagen."); return; }

    guardarEstado();
    std::string nombre = p_.agregarImagen(bytes, ext);
    int sel = vista_->seleccion;
    auto& cajas = diapo().cajas;
    if (sel >= 0 && sel < static_cast<int>(cajas.size()) && cajas[sel].tipo == Caja::IMAGEN) {
        cajas[sel].imagen = nombre;   // llenar (o cambiar) el marco elegido
    } else {
        // un marco vacio de la plantilla, si hay; si no, un cuadro nuevo centrado
        int vacio = -1;
        for (int i = 0; i < static_cast<int>(cajas.size()); i++)
            if (cajas[i].tipo == Caja::IMAGEN && cajas[i].imagen.empty()) { vacio = i; break; }
        if (vacio >= 0) {
            cajas[vacio].imagen = nombre;
            sel = vacio;
        } else {
            Caja c;
            c.tipo = Caja::IMAGEN;
            c.imagen = nombre;
            double f = std::min(1000.0 / iw, 600.0 / ih);
            c.w = static_cast<int>(iw * f);
            c.h = static_cast<int>(ih * f);
            c.x = (Presentacion::ANCHO - c.w) / 2;
            c.y = (Presentacion::ALTO - c.h) / 2 + 50;
            cajas.push_back(c);
            sel = static_cast<int>(cajas.size()) - 1;
        }
    }
    vista_->seleccion = sel;
    cambio();
}

void EditorPresenta::eliminarCuadro() {
    terminarEdicion();
    int s = vista_->seleccion;
    if (s < 0 || s >= static_cast<int>(diapo().cajas.size())) return;
    guardarEstado();
    diapo().cajas.erase(diapo().cajas.begin() + s);
    vista_->seleccion = -1;
    cambio();
}

void EditorPresenta::editarTexto(int i) {
    terminarEdicion();
    if (i < 0 || i >= static_cast<int>(diapo().cajas.size())) return;
    const Caja& c = diapo().cajas[i];
    int x, y, w, h;
    vista_->rectPantalla(c, x, y, w, h);
    // que entre en la ventana aunque el cuadro se salga de la diapositiva
    x = std::max(vista_->x(), x);
    y = std::max(vista_->y(), y);
    w = std::max(120, std::min(w, vista_->x() + vista_->w() - x));
    h = std::max(60, std::min(h, vista_->y() + vista_->h() - y));
    editando_ = i;
    vista_->seleccion = i;
    entrada_->resize(x, y, w, h);
    double e = static_cast<double>(w) / std::max(1, c.w);
    entrada_->cargar(c, std::max(11, std::min(36, static_cast<int>(c.tamano * std::min(e, 1.0) * 0.9))));
    entrada_->show();
    entrada_->take_focus();
    window_->redraw();
}

void EditorPresenta::terminarEdicion() {
    if (editando_ < 0) return;
    int i = editando_;
    editando_ = -1;   // antes de esconder: hide() manda FL_UNFOCUS y volveria a entrar aqui
    Caja nueva;
    entrada_->leer(nueva.texto, nueva.estilos);
    entrada_->hide();
    if (i < static_cast<int>(diapo().cajas.size())) {
        Caja& c = diapo().cajas[i];
        // la negrita de todo el cuadro paso a cada letra al editar: se vuelve a juntar
        nueva.negrita = false;
        nueva.normalizarEstilos();
        if (c.texto != nueva.texto || c.estilos != nueva.estilos || c.negrita != nueva.negrita) {
            guardarEstado();
            c.texto = nueva.texto;
            c.estilos = nueva.estilos;
            c.negrita = nueva.negrita;
            cambio();
        }
    }
    vista_->take_focus();
    window_->redraw();
}

void EditorPresenta::tamanoLetra(int delta) {
    terminarEdicion();
    int s = vista_->seleccion;
    if (s < 0 || s >= static_cast<int>(diapo().cajas.size()) || diapo().cajas[s].tipo != Caja::TEXTO) return;
    guardarEstado();
    int& t = diapo().cajas[s].tamano;
    // pasos de ~15 %, como los botones de "agrandar letra" de otros programas
    t = delta > 0 ? std::min(300, t + std::max(2, t * 15 / 100)) : std::max(12, t - std::max(2, t * 15 / 100));
    cambio();
}

void EditorPresenta::alternar(bool Caja::*campo) {
    terminarEdicion();
    int s = vista_->seleccion;
    if (s < 0 || s >= static_cast<int>(diapo().cajas.size()) || diapo().cajas[s].tipo != Caja::TEXTO) return;
    guardarEstado();
    diapo().cajas[s].*campo = !(diapo().cajas[s].*campo);
    cambio();
}

void EditorPresenta::formatoTexto(int bit) {
    if (editando_ >= 0) { entrada_->alternar(bit); return; }
    if (bit == Caja::NEGRITA) { alternar(&Caja::negrita); return; }
    // sin editar: a todo el texto del cuadro
    int s = vista_->seleccion;
    if (s < 0 || s >= static_cast<int>(diapo().cajas.size()) || diapo().cajas[s].tipo != Caja::TEXTO) return;
    guardarEstado();
    Caja& c = diapo().cajas[s];
    c.estilos.resize(c.texto.size(), Caja::ESTILO_BASE);
    bool todos = true;
    for (size_t i = 0; i < c.texto.size(); i++) if (c.texto[i] != '\n' && !(c.bits(i) & bit)) todos = false;
    for (size_t i = 0; i < c.estilos.size(); i++)
        c.estilos[i] = static_cast<char>(Caja::ESTILO_BASE + (todos ? (c.bits(i) & ~bit) : (c.bits(i) | bit)));
    c.normalizarEstilos();
    cambio();
}

void EditorPresenta::elegirTema() {
    terminarEdicion();
    const auto& temas = Presentacion::temas();
    // un menu emergente con los temas; se aplica a todas las diapositivas
    std::vector<Fl_Menu_Item> items;
    for (const Tema& t : temas) items.push_back({t.nombre, 0, nullptr, nullptr, 0, 0, 0, 0, 0});
    items.push_back({nullptr, 0, nullptr, nullptr, 0, 0, 0, 0, 0});
    const Fl_Menu_Item* m = items.data()->popup(vista_->x() + 40, vista_->y() + 10, "Tema (a todas las diapositivas)");
    if (!m) return;
    const Tema& t = temas[static_cast<size_t>(m - items.data())];
    guardarEstado();
    for (Diapositiva& d : p_.diapositivas) Presentacion::aplicarTema(t, d);
    miniaturas_->invalidar(-1);
    cambio();
}

void EditorPresenta::alternarCentro() {
    terminarEdicion();
    int s = vista_->seleccion;
    if (s < 0 || s >= static_cast<int>(diapo().cajas.size()) || diapo().cajas[s].tipo != Caja::TEXTO) return;
    guardarEstado();
    Caja& c = diapo().cajas[s];
    c.alineacion = c.alineacion == Caja::CENTRO ? Caja::IZQUIERDA : Caja::CENTRO;
    cambio();
}

// ---- presentar y exportar ------------------------------------------------------------------------

void EditorPresenta::presentar(bool desdeElPrincipio) {
    terminarEdicion();
    Pantalla pant(&p_, desdeElPrincipio ? 0 : actual_);
    // Con un proyector o un segundo monitor, la presentacion va a la pantalla
    // donde NO esta el editor (lo comun: la laptop muestra el editor y el
    // proyector las diapositivas). Con una sola pantalla, en esa.
    int pantallas = Fl::screen_count();
    int destino = window_->screen_num();
    if (pantallas > 1)
        for (int i = 0; i < pantallas; i++)
            if (i != window_->screen_num()) { destino = i; break; }
    int X, Y, W, H;
    Fl::screen_xywh(X, Y, W, H, destino);
    pant.resize(X, Y, W, H);
    pant.fullscreen_screens(destino, destino, destino, destino);
    pant.fullscreen();
    pant.set_modal();   // el teclado siempre va a la presentacion, aunque el editor recupere el foco
    pant.show();
    Fl::focus(&pant);
    while (pant.shown()) Fl::wait();
    window_->show();
}

bool EditorPresenta::exportarPdfA(const Presentacion& p, const std::string& ruta, std::string& error) {
    SuperficiePdf pdf;
    if (!pdf.empezar(ruta, Fl_Paged_Device::A4, Fl_Paged_Device::LANDSCAPE, error)) return false;
    paginasPdf(p, pdf);
    return pdf.terminar(error);
}

void EditorPresenta::exportarPdf() {
    terminarEdicion();
    std::string sugerido = gestor_->ruta().empty() ? "presentacion.pdf"
                                                   : archivo::cambiarExtension(archivo::nombre(gestor_->ruta()), "pdf");
    SuperficiePdf pdf;
    std::string error;
    int r = pdf.dialogo(sugerido, Fl_Paged_Device::LANDSCAPE, error);
    if (r == 1) return;
    if (r == 0) {
        paginasPdf(p_, pdf);
        if (pdf.terminar(error)) return;
    }
    fl_alert("%s", error.empty() ? "No se pudo crear el PDF." : error.c_str());
}
