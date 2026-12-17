#include "superficie_pdf.h"
#include <FL/Fl.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_Graphics_Driver.H>
#include <FL/Fl_Pixmap.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Window.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include "archivo.h"
#include "config.h"
#include <utility>

namespace {

struct Recorte {
    int x, y, w, h;
    bool todo;   // push_no_clip: sin recorte
};

}  // namespace

// Traduce las llamadas de dibujo de FLTK a operadores de PDF. Las coordenadas de FLTK
// (en puntos, y hacia abajo) se pasan a las del PDF (y hacia arriba) con margen,
// origen y escala de la superficie.
class ControladorPdf : public Fl_Graphics_Driver {
public:
    pdf::Documento* doc = nullptr;
    double altoPagina = 792, margenX = 12, margenY = 12;
    double ox = 0, oy = 0, sx = 1, sy = 1;
    bool enPagina = false;
    std::vector<std::pair<double, double>> traslados;

    ControladorPdf() { font_ = FL_HELVETICA; size_ = 12; color_ = FL_BLACK; }

    double X(double x) const { return margenX + (ox + x) * sx; }
    double Y(double y) const { return altoPagina - (margenY + (oy + y) * sy); }
    std::string P(double x, double y) const { return pdf::num(X(x)) + " " + pdf::num(Y(y)); }

    void empezarPagina() {
        recortes_.clear();
        enPagina = true;
        doc->op("q");
        sucio();
    }
    void terminarPagina() {
        doc->op("Q");
        enPagina = false;
    }

    // ---- color y trazo ----
    void color(Fl_Color c) override {
        color_ = c;
        Fl::get_color(c, r_, g_, b_);
        rellenoOk_ = trazoOk_ = false;
    }
    void color(uchar r, uchar g, uchar b) override {
        color_ = fl_rgb_color(r, g, b);
        r_ = r; g_ = g; b_ = b;
        rellenoOk_ = trazoOk_ = false;
    }
    Fl_Color color() override { return color_; }

    void line_style(int estilo, int ancho, char* guiones) override {
        estilo_ = estilo;
        anchoLinea_ = ancho > 0 ? ancho : 1;
        guiones_.clear();
        if (guiones)
            for (char* g = guiones; *g; g++) guiones_.push_back(static_cast<unsigned char>(*g));
        lineaOk_ = false;
    }

    // ---- figuras ----
    void point(int x, int y) override { rectf(x, y, 1, 1); }
    void rect(int x, int y, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        trazo();
        doc->op(pdf::num(X(x + 0.5)) + " " + pdf::num(Y(y + h - 0.5)) + " " + pdf::num((w - 1) * sx) + " " +
                pdf::num((h - 1) * sy) + " re S");
    }
    void rectf(int x, int y, int w, int h) override {
        if (w <= 0 || h <= 0) return;
        relleno();
        doc->op(pdf::num(X(x)) + " " + pdf::num(Y(y + h)) + " " + pdf::num(w * sx) + " " + pdf::num(h * sy) + " re f");
    }
    void colored_rectf(int x, int y, int w, int h, uchar r, uchar g, uchar b) override {
        color(r, g, b);
        rectf(x, y, w, h);
    }
    void line(int x, int y, int x1, int y1) override {
        trazo();
        doc->op(P(x + 0.5, y + 0.5) + " m " + P(x1 + 0.5, y1 + 0.5) + " l S");
    }
    void line(int x, int y, int x1, int y1, int x2, int y2) override {
        trazo();
        doc->op(P(x + 0.5, y + 0.5) + " m " + P(x1 + 0.5, y1 + 0.5) + " l " + P(x2 + 0.5, y2 + 0.5) + " l S");
    }
    void loop(int x0, int y0, int x1, int y1, int x2, int y2) override {
        trazo();
        doc->op(P(x0 + 0.5, y0 + 0.5) + " m " + P(x1 + 0.5, y1 + 0.5) + " l " + P(x2 + 0.5, y2 + 0.5) + " l s");
    }
    void loop(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3) override {
        trazo();
        doc->op(P(x0 + 0.5, y0 + 0.5) + " m " + P(x1 + 0.5, y1 + 0.5) + " l " + P(x2 + 0.5, y2 + 0.5) + " l " +
                P(x3 + 0.5, y3 + 0.5) + " l s");
    }
    void polygon(int x0, int y0, int x1, int y1, int x2, int y2) override {
        relleno();
        doc->op(P(x0, y0) + " m " + P(x1, y1) + " l " + P(x2, y2) + " l h f");
    }
    void polygon(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3) override {
        relleno();
        doc->op(P(x0, y0) + " m " + P(x1, y1) + " l " + P(x2, y2) + " l " + P(x3, y3) + " l h f");
    }

    // fl_begin_line / fl_vertex / fl_end_*: los puntos los guarda la clase base en xpoint.
    void begin_points() override { n = 0; gap_ = 0; huecos_.clear(); what = POINTS; }
    void begin_line() override { n = 0; gap_ = 0; huecos_.clear(); what = LINE; }
    void begin_loop() override { n = 0; gap_ = 0; huecos_.clear(); what = LOOP; }
    void begin_polygon() override { n = 0; gap_ = 0; huecos_.clear(); what = POLYGON; }
    void begin_complex_polygon() override { n = 0; gap_ = 0; huecos_.clear(); what = COMPLEX_POLYGON; }
    void end_points() override {
        for (int i = 0; i < n; i++) rectf(static_cast<int>(xpoint[i].x), static_cast<int>(xpoint[i].y), 1, 1);
    }
    void end_line() override {
        if (n < 2) return;
        trazo();
        doc->op(camino(0, n) + "S");
    }
    void end_polygon() override {
        fixloop();
        if (n < 3) return;
        relleno();
        doc->op(camino(0, n) + "h f");
    }
    void gap() override {
        Fl_Graphics_Driver::gap();
        if (huecos_.empty() || huecos_.back() != gap_) huecos_.push_back(gap_);
    }
    void end_complex_polygon() override {
        gap();
        if (n < 3) return;
        relleno();
        std::string s;
        int ini = 0;
        for (int fin : huecos_) {
            if (fin - ini >= 3) s += camino(ini, fin) + "h ";
            ini = fin;
        }
        if (n - ini >= 3) s += camino(ini, n) + "h ";
        if (!s.empty()) doc->op(s + "f*");
    }
    void circle(double x, double y, double r) override {
        double cx = x * m.a + y * m.c + m.x, cy = x * m.b + y * m.d + m.y;
        double rx = r * std::sqrt(m.a * m.a + m.b * m.b), ry = r * std::sqrt(m.c * m.c + m.d * m.d);
        for (int i = 0; i < 72; i++) {
            double a = i * M_PI / 36;
            transformed_vertex(cx + rx * std::cos(a), cy - ry * std::sin(a));
        }
        if (what == LINE || what == LOOP) transformed_vertex(cx + rx, cy);
    }
    void arc(double x, double y, double r, double ini, double fin) override {
        int pasos = std::max(2, static_cast<int>(std::fabs(fin - ini) / 5) + 1);
        for (int i = 0; i <= pasos; i++) {
            double a = (ini + (fin - ini) * i / pasos) * M_PI / 180;
            vertex(x + r * std::cos(a), y - r * std::sin(a));
        }
    }
    void arc(int x, int y, int w, int h, double a1, double a2) override {
        if (w <= 0 || h <= 0) return;
        trazo();
        doc->op(elipse(x, y, w, h, a1, a2, false) + "S");
    }
    void pie(int x, int y, int w, int h, double a1, double a2) override {
        if (w <= 0 || h <= 0) return;
        relleno();
        doc->op(elipse(x, y, w, h, a1, a2, true) + "h f");
    }

    // ---- recorte ----
    void push_clip(int x, int y, int w, int h) override {
        Recorte r{x, y, std::max(0, w), std::max(0, h), false};
        if (!recortes_.empty() && !recortes_.back().todo) {
            const Recorte& a = recortes_.back();
            int x2 = std::min(r.x + r.w, a.x + a.w), y2 = std::min(r.y + r.h, a.y + a.h);
            r.x = std::max(r.x, a.x);
            r.y = std::max(r.y, a.y);
            r.w = std::max(0, x2 - r.x);
            r.h = std::max(0, y2 - r.y);
        }
        recortes_.push_back(r);
        restore_clip();
    }
    void push_no_clip() override {
        recortes_.push_back({0, 0, 0, 0, true});
        restore_clip();
    }
    void pop_clip() override {
        if (!recortes_.empty()) recortes_.pop_back();
        restore_clip();
    }
    void restore_clip() override {
        if (!doc || !enPagina) return;
        doc->op("Q q");
        if (!recortes_.empty() && !recortes_.back().todo) {
            const Recorte& r = recortes_.back();
            doc->op(pdf::num(X(r.x)) + " " + pdf::num(Y(r.y + r.h)) + " " + pdf::num(r.w * sx) + " " +
                    pdf::num(r.h * sy) + " re W n");
        }
        sucio();   // Q devuelve el color y la linea al estado de la pagina
    }
    int not_clipped(int x, int y, int w, int h) override {
        if (recortes_.empty() || recortes_.back().todo) return 1;
        const Recorte& r = recortes_.back();
        return x < r.x + r.w && x + w > r.x && y < r.y + r.h && y + h > r.y;
    }
    int clip_box(int x, int y, int w, int h, int& X_, int& Y_, int& W_, int& H_) override {
        X_ = x; Y_ = y; W_ = w; H_ = h;
        if (recortes_.empty() || recortes_.back().todo) return 0;
        const Recorte& r = recortes_.back();
        int x2 = std::min(x + w, r.x + r.w), y2 = std::min(y + h, r.y + r.h);
        X_ = std::max(x, r.x);
        Y_ = std::max(y, r.y);
        W_ = std::max(0, x2 - X_);
        H_ = std::max(0, y2 - Y_);
        return X_ != x || Y_ != y || W_ != w || H_ != h;
    }

    // ---- texto ----
    void font(Fl_Font f, Fl_Fontsize s) override {
        font_ = f;
        size_ = s;
        fuente_ = fuentePdf(f);
    }
    Fl_Font font() override { return font_; }
    Fl_Fontsize size() override { return size_; }
    double width(const char* s, int n) override { return pdf::ancho(fuente_, pdf::aWinAnsi(std::string(s, n)), size_); }
    double width(unsigned int c) override {
        unsigned char w = pdf::winAnsiDe(c);
        return pdf::anchoCaracter(fuente_, w ? w : '?', size_);
    }
    int height() override { return static_cast<int>(size_ * 1.17 + 0.5); }
    int descent() override { return std::max(1, static_cast<int>(pdf::descendente(fuente_, size_) + 0.5)); }
    void text_extents(const char* s, int n, int& dx, int& dy, int& w, int& h) override {
        dx = 0;
        dy = -static_cast<int>(pdf::ascendente(fuente_, size_) + 0.5);
        w = static_cast<int>(width(s, n) + 0.5);
        h = static_cast<int>(pdf::ascendente(fuente_, size_) + pdf::descendente(fuente_, size_) + 0.5);
    }
    void draw(const char* s, int n, int x, int y) override { texto(s, n, x, y, 0); }
    void draw(const char* s, int n, float x, float y) override { texto(s, n, x, y, 0); }
    void draw(int angulo, const char* s, int n, int x, int y) override { texto(s, n, x, y, angulo); }
    void rtl_draw(const char* s, int n, int x, int y) override { texto(s, n, x - width(s, n), y, 0); }

    // ---- imagenes ----
    void draw_rgb(Fl_RGB_Image* img, int XP, int YP, int WP, int HP, int cx, int cy) override {
        if (!img || !img->data() || !img->data()[0] || WP <= 0 || HP <= 0) return;
        std::string nombre;
        auto it = imagenes_.find(img);
        if (it != imagenes_.end() && it->second.first == img->data()[0]) nombre = it->second.second;
        else {
            nombre = registrar(reinterpret_cast<const uchar*>(img->data()[0]), img->data_w(), img->data_h(), img->d(),
                               img->ld());
            if (nombre.empty()) return;
            imagenes_[img] = {img->data()[0], nombre};
        }
        colocar(nombre, XP - cx, YP - cy, img->w(), img->h(), XP, YP, WP, HP);
    }
    void draw_pixmap(Fl_Pixmap* pxm, int XP, int YP, int WP, int HP, int cx, int cy) override {
        Fl_RGB_Image rgb(pxm, FL_WHITE);
        std::string nombre = registrar(rgb.array, rgb.data_w(), rgb.data_h(), rgb.d(), rgb.ld());
        if (!nombre.empty()) colocar(nombre, XP - cx, YP - cy, pxm->w(), pxm->h(), XP, YP, WP, HP);
    }
    void draw_bitmap(Fl_Bitmap*, int, int, int, int, int, int) override {}
    void draw_image(const uchar* buf, int X_, int Y_, int W, int H, int D, int L) override {
        if (!buf || W <= 0 || H <= 0 || D < 1 || D > 4) return;
        std::string nombre = registrar(buf, W, H, D, L);
        if (!nombre.empty()) colocar(nombre, X_, Y_, W, H, X_, Y_, W, H);
    }
    void draw_image_mono(const uchar* buf, int X_, int Y_, int W, int H, int D, int L) override {
        if (!buf || W <= 0 || H <= 0 || D < 1) return;
        std::vector<uchar> g(static_cast<size_t>(W) * H);
        int paso = L ? L : W * D;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) g[static_cast<size_t>(y) * W + x] = buf[static_cast<size_t>(y) * paso + x * D];
        draw_image(g.data(), X_, Y_, W, H, 1, 0);
    }
    void draw_image(Fl_Draw_Image_Cb cb, void* datos, int X_, int Y_, int W, int H, int D) override {
        if (W <= 0 || H <= 0 || D < 1 || D > 4) return;
        std::vector<uchar> buf(static_cast<size_t>(W) * H * D);
        for (int y = 0; y < H; y++) cb(datos, 0, y, W, &buf[static_cast<size_t>(y) * W * D]);
        draw_image(buf.data(), X_, Y_, W, H, D, 0);
    }
    void draw_image_mono(Fl_Draw_Image_Cb cb, void* datos, int X_, int Y_, int W, int H, int D) override {
        draw_image(cb, datos, X_, Y_, W, H, D);
    }

    int has_feature(driver_feature f) override { return f & PRINTER; }
    char can_do_alpha_blending() override { return 1; }

private:
    uchar r_ = 0, g_ = 0, b_ = 0;
    bool rellenoOk_ = false, trazoOk_ = false, lineaOk_ = false;
    int estilo_ = 0, anchoLinea_ = 1;
    std::vector<int> guiones_;
    int fuente_ = 0;
    std::vector<Recorte> recortes_;
    std::vector<int> huecos_;
    std::map<const Fl_RGB_Image*, std::pair<const char*, std::string>> imagenes_;

    void sucio() { rellenoOk_ = trazoOk_ = lineaOk_ = false; }
    void relleno() {
        if (rellenoOk_) return;
        doc->colorRelleno(r_, g_, b_);
        rellenoOk_ = true;
    }
    void trazo() {
        if (!trazoOk_) {
            doc->colorTrazo(r_, g_, b_);
            trazoOk_ = true;
        }
        if (lineaOk_) return;
        lineaOk_ = true;
        double w = anchoLinea_ * sx;
        int tipo = estilo_ & 0xff, cap = (estilo_ >> 8) & 0xf, union_ = (estilo_ >> 12) & 0xf;
        int capPdf = cap == 1 ? 0 : cap == 2 ? 1 : cap == 3 ? 2 : (tipo || !guiones_.empty() ? 0 : 2);
        std::string d = "[";
        std::vector<double> patron;
        if (!guiones_.empty()) for (int g : guiones_) patron.push_back(g);
        else if (tipo == FL_DASH) patron = {3, 2};
        else if (tipo == FL_DOT) patron = {1, 1};
        else if (tipo == FL_DASHDOT) patron = {3, 1, 1, 1};
        else if (tipo == FL_DASHDOTDOT) patron = {3, 1, 1, 1, 1, 1};
        for (double p : patron) d += pdf::num(guiones_.empty() ? p * w : p * sx) + " ";
        d += "] 0 d";
        doc->op(pdf::num(w) + " w " + std::to_string(capPdf) + " J " + std::to_string(union_ ? union_ - 1 : 0) + " j " + d);
    }

    std::string camino(int ini, int fin) const {
        std::string s;
        for (int i = ini; i < fin; i++) s += P(xpoint[i].x, xpoint[i].y) + (i == ini ? " m " : " l ");
        return s;
    }

    std::string elipse(int x, int y, int w, int h, double a1, double a2, bool centro) const {
        double cx = x + w / 2.0, cy = y + h / 2.0, rx = w / 2.0, ry = h / 2.0;
        int pasos = std::max(2, static_cast<int>(std::fabs(a2 - a1) / 4) + 1);
        std::string s;
        if (centro) s = P(cx, cy) + " m ";
        for (int i = 0; i <= pasos; i++) {
            double a = (a1 + (a2 - a1) * i / pasos) * M_PI / 180;
            s += P(cx + rx * std::cos(a), cy - ry * std::sin(a)) + (i == 0 && !centro ? " m " : " l ");
        }
        return s;
    }

    static int fuentePdf(Fl_Font f) {
        if (f >= 0 && f < 4) return pdf::fuente(pdf::HELVETICA, f);
        if (f >= 4 && f < 8) return pdf::fuente(pdf::COURIER, f - 4);
        if (f >= 8 && f < 12) return pdf::fuente(pdf::TIMES, f - 8);
        if (f == FL_SCREEN) return pdf::fuente(pdf::COURIER, 0);
        if (f == FL_SCREEN_BOLD) return pdf::fuente(pdf::COURIER, pdf::NEGRITA);
        if (f < 16) return 0;
        // fuentes del sistema ("BDejaVu Serif"...): la estandar mas parecida
        const char* nombre = Fl::get_font(f);
        if (!nombre) return 0;
        std::string n = nombre;
        int estilo = 0;
        if (!n.empty() && (n[0] == 'B' || n[0] == 'I' || n[0] == 'P') && n.size() > 1 && std::isupper(static_cast<unsigned char>(n[1]))) {
            estilo = n[0] == 'B' ? pdf::NEGRITA : n[0] == 'I' ? pdf::CURSIVA : pdf::NEGRITA | pdf::CURSIVA;
            n = n.substr(1);
        }
        for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (n.find("bold") != std::string::npos) estilo |= pdf::NEGRITA;
        if (n.find("italic") != std::string::npos || n.find("oblique") != std::string::npos) estilo |= pdf::CURSIVA;
        if (n.find("mono") != std::string::npos || n.find("courier") != std::string::npos) return pdf::fuente(pdf::COURIER, estilo);
        bool sans = n.find("sans") != std::string::npos;
        if (!sans && (n.find("serif") != std::string::npos || n.find("times") != std::string::npos ||
                      n.find("roman") != std::string::npos || n.find("georgia") != std::string::npos))
            return pdf::fuente(pdf::TIMES, estilo);
        return pdf::fuente(pdf::HELVETICA, estilo);
    }

    void texto(const char* s, int n, double x, double y, int angulo) {
        if (!s || n <= 0) return;
        std::string w = pdf::aWinAnsi(std::string(s, n));
        if (w.empty()) return;
        relleno();
        std::string f = doc->nombreFuenteUsada(fuente_);
        double tam = size_ * sy;
        if (angulo == 0) {
            doc->op("BT /" + f + " " + pdf::num(tam) + " Tf " + P(x, y) + " Td " + pdf::cadena(w) + " Tj ET");
            return;
        }
        double a = angulo * M_PI / 180, c = std::cos(a), sn = std::sin(a);
        doc->op("BT /" + f + " " + pdf::num(tam) + " Tf " + pdf::num(c) + " " + pdf::num(sn) + " " + pdf::num(-sn) + " " +
                pdf::num(c) + " " + P(x, y) + " Tm " + pdf::cadena(w) + " Tj ET");
    }

    std::string registrar(const uchar* datos, int w, int h, int d, int ld) {
        if (!datos || w <= 0 || h <= 0 || d < 1 || d > 4) return std::string();
        int paso = ld ? ld : w * d;
        bool gris = d < 3, alfa = d == 2 || d == 4;
        std::vector<uchar> px(static_cast<size_t>(w) * h * (gris ? 1 : 3)), a;
        if (alfa) a.resize(static_cast<size_t>(w) * h);
        size_t k = 0, j = 0;
        for (int y = 0; y < h; y++) {
            const uchar* fila = datos + static_cast<size_t>(y) * paso;
            for (int x = 0; x < w; x++) {
                const uchar* p = fila + x * d;
                if (gris) px[k++] = p[0];
                else { px[k++] = p[0]; px[k++] = p[1]; px[k++] = p[2]; }
                if (alfa) a[j++] = p[d - 1];
            }
        }
        return doc->imagen(px, w, h, gris ? 1 : 3, a);
    }

    void colocar(const std::string& nombre, int x, int y, int w, int h, int XP, int YP, int WP, int HP) {
        doc->op("q " + pdf::num(X(XP)) + " " + pdf::num(Y(YP + HP)) + " " + pdf::num(WP * sx) + " " + pdf::num(HP * sy) +
                " re W n " + pdf::num(w * sx) + " 0 0 " + pdf::num(h * sy) + " " + P(x, y + h) + " cm /" + nombre + " Do Q");
    }
};

// ---- SuperficiePdf --------------------------------------------------------------------

SuperficiePdf::SuperficiePdf() {
    ctl_ = new ControladorPdf;
    ctl_->doc = &doc_;
    driver(ctl_);
}

SuperficiePdf::~SuperficiePdf() {
    if (empezado_ && Fl_Surface_Device::surface() == this) Fl_Surface_Device::pop_current();
    delete ctl_;
}

bool SuperficiePdf::empezar(const std::string& ruta, Page_Format formato, Page_Layout orientacion, std::string& error) {
    if (ruta.empty()) {
        error = "Falta el nombre del archivo PDF.";
        return false;
    }
    ruta_ = ruta;
    ancho_ = page_formats[formato].width;
    alto_ = page_formats[formato].height;
    if (orientacion & LANDSCAPE) std::swap(ancho_, alto_);
    margen_ = formato == A4 ? 18 : 12;   // como Fl_PDF_File_Surface: lo maquetado no cambia
    ctl_->altoPagina = alto_;
    ctl_->margenX = ctl_->margenY = margen_;
    ctl_->ox = ctl_->oy = 0;
    ctl_->sx = ctl_->sy = 1;
    doc_.titulo = archivo::nombre(ruta);
    empezado_ = true;
    Fl_Surface_Device::push_current(this);
    return true;
}

int SuperficiePdf::dialogo(const std::string& sugerido, Page_Layout orientacion, std::string& error) {
    const char* r = fl_file_chooser("Exportar a PDF", "Documento PDF (*.pdf)", sugerido.c_str());
    if (!r) return 1;
    std::string ruta = r;
    if (archivo::extension(ruta) != "pdf") ruta += ".pdf";
    if (archivo::existe(ruta) &&
        fl_choice("Ya existe %s.\n¿Reemplazarlo?", "Cancelar", "Reemplazar", nullptr, archivo::nombre(ruta).c_str()) != 1)
        return 1;

    // Tamano y orientacion (se recuerda el tamano elegido)
    static const Page_Format FORMATOS[] = {LETTER, A4, LEGAL};
    Fl_Window ventana(340, 130, "Exportar a PDF");
    Fl_Choice tam(150, 15, 170, 26, "Tamaño de página:");
    tam.add("Carta|A4|Oficio");
    std::string guardado = Config::global().texto("general.pdf_tamano", "carta");
    tam.value(guardado == "a4" ? 1 : guardado == "oficio" ? 2 : 0);
    Fl_Choice ori(150, 50, 170, 26, "Orientación:");
    ori.add("Vertical|Horizontal");
    ori.value(orientacion & LANDSCAPE ? 1 : 0);
    Fl_Button cancelar(140, 90, 90, 28, "Cancelar");
    Fl_Return_Button aceptar(240, 90, 90, 28, "Exportar");
    int resp = 0;
    cancelar.callback([](Fl_Widget*, void* v) { *static_cast<int*>(v) = 1; }, &resp);
    aceptar.callback([](Fl_Widget*, void* v) { *static_cast<int*>(v) = 2; }, &resp);
    ventana.callback([](Fl_Widget*, void* v) { *static_cast<int*>(v) = 1; }, &resp);
    ventana.end();
    ventana.set_modal();
    ventana.show();
    while (ventana.shown() && resp == 0) Fl::wait();
    ventana.hide();
    if (resp != 2) return 1;
    static const char* NOMBRES[] = {"carta", "a4", "oficio"};
    Config::global().poner("general.pdf_tamano", NOMBRES[tam.value()]);
    return empezar(ruta, FORMATOS[tam.value()], ori.value() ? LANDSCAPE : PORTRAIT, error) ? 0 : 2;
}

int SuperficiePdf::begin_page() {
    if (!empezado_) return 1;
    if (enPagina_) end_page();
    doc_.pagina(ancho_, alto_);
    enPagina_ = true;
    ctl_->ox = ctl_->oy = 0;
    ctl_->traslados.clear();
    x_offset = y_offset = 0;
    ctl_->empezarPagina();
    fl_color(FL_BLACK);
    fl_line_style(0);
    return 0;
}

int SuperficiePdf::end_page() {
    if (!enPagina_) return 1;
    ctl_->terminarPagina();
    enPagina_ = false;
    return 0;
}

bool SuperficiePdf::terminar(std::string& error) {
    if (!empezado_) {
        error = "El PDF no se empezó.";
        return false;
    }
    if (enPagina_) end_page();
    if (Fl_Surface_Device::surface() == this) Fl_Surface_Device::pop_current();
    empezado_ = false;
    return doc_.guardar(ruta_, error);
}

void SuperficiePdf::end_job() {
    std::string e;
    terminar(e);
}

int SuperficiePdf::printable_rect(int* w, int* h) {
    if (w) *w = static_cast<int>((ancho_ - 2 * margen_) / ctl_->sx + 0.5);
    if (h) *h = static_cast<int>((alto_ - 2 * margen_) / ctl_->sy + 0.5);
    return 0;
}

void SuperficiePdf::margins(int* left, int* top, int* right, int* bottom) {
    if (left) *left = margen_;
    if (top) *top = margen_;
    if (right) *right = margen_;
    if (bottom) *bottom = margen_;
}

void SuperficiePdf::origin(int x, int y) {
    x_offset = x;
    y_offset = y;
    ctl_->ox = x;
    ctl_->oy = y;
    ctl_->restore_clip();
}

void SuperficiePdf::origin(int* x, int* y) {
    if (x) *x = x_offset;
    if (y) *y = y_offset;
}

void SuperficiePdf::scale(float sx, float sy) {
    ctl_->sx = sx > 0 ? sx : 1;
    ctl_->sy = sy > 0 ? sy : ctl_->sx;
}

void SuperficiePdf::translate(int x, int y) {
    ctl_->traslados.push_back({ctl_->ox, ctl_->oy});
    ctl_->ox += x;
    ctl_->oy += y;
}

void SuperficiePdf::untranslate() {
    if (ctl_->traslados.empty()) return;
    ctl_->ox = ctl_->traslados.back().first;
    ctl_->oy = ctl_->traslados.back().second;
    ctl_->traslados.pop_back();
}
