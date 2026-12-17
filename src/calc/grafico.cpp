#include "grafico.h"
#include "superficie_pdf.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <FL/Fl.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_File_Chooser.H>
#include <FL/Fl_Image_Surface.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include "archivo.h"
#include <cstdlib>

namespace grafico {

namespace {

Fl_Color colorSerie(size_t i) {
    static const unsigned char paleta[][3] = {{41, 98, 186}, {214, 98, 31}, {33, 140, 72}, {170, 52, 120},
                                              {120, 110, 30}, {60, 150, 170}, {130, 90, 190}, {200, 50, 50}};
    const unsigned char* c = paleta[i % 8];
    return fl_rgb_color(c[0], c[1], c[2]);
}

std::string corto(double v) {
    char buf[32];
    if (std::fabs(v) >= 1e6) std::snprintf(buf, sizeof buf, "%.3gM", v / 1e6);
    else if (std::fabs(v) >= 1e4) std::snprintf(buf, sizeof buf, "%.4gk", v / 1e3);
    else std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

void leyenda(const DatosGrafico& d, Tipo t, int x, int y, int w) {
    fl_font(FL_HELVETICA, 11);
    int cx = x;
    size_t n = t == PASTEL ? d.etiquetas.size() : d.series.size();
    for (size_t i = 0; i < n && i < 24; i++) {
        std::string nombre = t == PASTEL ? d.etiquetas[i] : d.series[i].nombre;
        int ancho = static_cast<int>(fl_width(nombre.c_str())) + 26;
        if (cx + ancho > x + w && cx > x) { cx = x; y += 16; }
        fl_color(colorSerie(i));
        fl_rectf(cx, y + 2, 10, 10);
        fl_color(FL_BLACK);
        fl_draw(nombre.c_str(), cx + 14, y + 11);
        cx += ancho;
    }
}

}  // namespace

void dibujar(const DatosGrafico& d, Tipo t, const std::string& titulo, int x, int y, int w, int h) {
    fl_color(FL_WHITE);
    fl_rectf(x, y, w, h);
    fl_color(FL_BLACK);
    fl_font(FL_HELVETICA_BOLD, 15);
    fl_draw(titulo.c_str(), x, y + 6, w, 20, FL_ALIGN_CENTER);
    int top = y + 34, bottom = y + h - 44;
    leyenda(d, t, x + 50, y + h - 30, w - 60);
    size_t n = d.etiquetas.size();
    if (n == 0 || d.series.empty()) return;

    if (t == PASTEL) {
        const auto& v = d.series[0].valores;
        double total = 0;
        for (double a : v) if (a > 0) total += a;
        if (total <= 0) { fl_draw("Sin valores positivos", x, top, w, bottom - top, FL_ALIGN_CENTER); return; }
        int r = std::max(10, std::min(w - 40, bottom - top) / 2);
        int cx = x + w / 2, cy = (top + bottom) / 2;
        double ang = 90;
        fl_font(FL_HELVETICA, 11);
        for (size_t i = 0; i < v.size(); i++) {
            if (v[i] <= 0) continue;
            double barrido = 360 * v[i] / total;
            fl_color(colorSerie(i));
            fl_pie(cx - r, cy - r, 2 * r, 2 * r, ang - barrido, ang);
            // porcentaje en el medio del trozo, si cabe
            if (barrido > 12) {
                double medio = (ang - barrido / 2) * M_PI / 180;
                char p[16];
                std::snprintf(p, sizeof p, "%.0f%%", 100 * v[i] / total);
                fl_color(FL_WHITE);
                fl_draw(p, cx + static_cast<int>(std::cos(medio) * r * 0.65) - 12, cy - static_cast<int>(std::sin(medio) * r * 0.65) + 4);
            }
            ang -= barrido;
        }
        return;
    }

    double mn = 0, mx = 0;
    for (const auto& s : d.series) for (double a : s.valores) { mn = std::min(mn, a); mx = std::max(mx, a); }
    double desde, hasta, paso;
    escalaEje(mn, mx, desde, hasta, paso);
    int izq = x + 56, der = x + w - 16;
    auto yDe = [&](double v) { return bottom - static_cast<int>((v - desde) / (hasta - desde) * (bottom - top)); };
    // cuadricula y eje
    fl_font(FL_HELVETICA, 11);
    for (double v = desde; v <= hasta + paso / 2; v += paso) {
        int yy = yDe(v);
        fl_color(std::fabs(v) < paso / 2 ? FL_DARK3 : fl_rgb_color(225, 225, 225));
        fl_line(izq, yy, der, yy);
        fl_color(FL_BLACK);
        std::string e = corto(std::fabs(v) < paso / 1e6 ? 0 : v);
        fl_draw(e.c_str(), x, yy - 7, izq - x - 6, 14, FL_ALIGN_RIGHT);
    }
    double ancho = static_cast<double>(der - izq) / n;
    // etiquetas del eje x: solo las que entran
    int cadaCuanto = std::max(1, static_cast<int>(std::ceil(60.0 / ancho)));
    for (size_t i = 0; i < n; i += cadaCuanto) {
        int cx = izq + static_cast<int>(ancho * (i + 0.5));
        fl_color(FL_BLACK);
        fl_draw(d.etiquetas[i].c_str(), cx - 40, bottom + 2, 80, 14, FL_ALIGN_CENTER | FL_ALIGN_CLIP);
    }
    size_t ns = d.series.size();
    for (size_t s = 0; s < ns; s++) {
        fl_color(colorSerie(s));
        const auto& v = d.series[s].valores;
        if (t == BARRAS) {
            double grupo = ancho * 0.8, barra = grupo / ns;
            for (size_t i = 0; i < n; i++) {
                if (v[i] == 0) continue;
                int bx = izq + static_cast<int>(ancho * i + ancho * 0.1 + barra * s);
                int y0 = yDe(0), y1 = yDe(v[i]);
                fl_rectf(bx, std::min(y0, y1), std::max(1, static_cast<int>(barra) - 1), std::max(1, std::abs(y1 - y0)));
            }
        } else {
            fl_line_style(FL_SOLID, 2);
            fl_begin_line();
            for (size_t i = 0; i < n; i++) fl_vertex(izq + ancho * (i + 0.5), yDe(v[i]));
            fl_end_line();
            fl_line_style(0);
            if (n <= 60)
                for (size_t i = 0; i < n; i++) fl_rectf(izq + static_cast<int>(ancho * (i + 0.5)) - 2, yDe(v[i]) - 2, 5, 5);
        }
    }
}

namespace {

class Lienzo : public Fl_Widget {
public:
    Lienzo(int x, int y, int w, int h, const DatosGrafico& d) : Fl_Widget(x, y, w, h), datos(d) {}
    DatosGrafico datos;
    Tipo tipo = BARRAS;
    std::string titulo;
    void draw() override { dibujar(datos, tipo, titulo, x(), y(), w(), h()); }
};

class Ventana : public Fl_Double_Window {
public:
    Ventana(const DatosGrafico& d, const std::string& titulo)
        : Fl_Double_Window(720, 500, "Gráfico"),
          tipo_(60, 8, 120, 26, "Tipo:"), titulo_(250, 8, 220, 26, "Título:"),
          png_(480, 8, 110, 26, "Guardar PNG..."), pdf_(596, 8, 116, 26, "Exportar PDF..."),
          lienzo_(8, 42, 704, 450, d) {
        tipo_.add("Barras|Líneas|Pastel");
        tipo_.value(0);
        tipo_.callback([](Fl_Widget* w, void* v) {
            Ventana* vt = static_cast<Ventana*>(v);
            vt->lienzo_.tipo = static_cast<Tipo>(static_cast<Fl_Choice*>(w)->value());
            vt->lienzo_.redraw();
        }, this);
        titulo_.value(titulo.c_str());
        lienzo_.titulo = titulo;
        titulo_.when(FL_WHEN_CHANGED);
        titulo_.callback([](Fl_Widget* w, void* v) {
            Ventana* vt = static_cast<Ventana*>(v);
            vt->lienzo_.titulo = static_cast<Fl_Input*>(w)->value();
            vt->lienzo_.redraw();
        }, this);
        png_.callback([](Fl_Widget*, void* v) { static_cast<Ventana*>(v)->guardarPng(); }, this);
        pdf_.callback([](Fl_Widget*, void* v) { static_cast<Ventana*>(v)->guardarPdf(); }, this);
        resizable(lienzo_);
        end();
        callback([](Fl_Widget* w, void*) {   // al cerrarla, la ventana se libera sola
            w->hide();
            Fl::delete_widget(w);
        });
    }
private:
    Fl_Choice tipo_;
    Fl_Input titulo_;
    Fl_Button png_, pdf_;
    Lienzo lienzo_;

    void guardarPng() {
        const char* r = fl_file_chooser("Guardar gráfico como PNG", "Imagen PNG (*.png)", "grafico.png");
        if (!r) return;
        std::string ruta = archivo::extension(r) == "png" ? r : std::string(r) + ".png";
        Fl_Image_Surface sup(900, 560);
        Fl_Surface_Device::push_current(&sup);
        dibujar(lienzo_.datos, lienzo_.tipo, lienzo_.titulo, 0, 0, 900, 560);
        Fl_Surface_Device::pop_current();
        Fl_RGB_Image* img = sup.image();
        if (fl_write_png(ruta.c_str(), img) != 0) fl_alert("No se pudo guardar la imagen.");
        delete img;
    }

    void guardarPdf() {
        SuperficiePdf pdf;
        std::string error;
        int r = pdf.dialogo("grafico.pdf", Fl_Paged_Device::PORTRAIT, error);
        if (r == 1) return;
        if (r == 0) {
            pdf.begin_page();
            int w, h;
            pdf.printable_rect(&w, &h);
            int gw = w - 40, gh = std::min(h - 40, gw * 5 / 8);
            dibujar(lienzo_.datos, lienzo_.tipo, lienzo_.titulo, 20, 20, gw, gh);
            pdf.end_page();
            if (pdf.terminar(error)) return;
        }
        fl_alert("%s", error.empty() ? "No se pudo crear el PDF." : error.c_str());
    }
};

}  // namespace

void mostrar(const DatosGrafico& d, const std::string& titulo) {
    Ventana* v = new Ventana(d, titulo);
    v->show();
}

}  // namespace grafico
