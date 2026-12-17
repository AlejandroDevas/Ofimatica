#ifndef PDF_H
#define PDF_H

#include <map>
#include <string>
#include <vector>

// Escritor de PDF propio (sin FLTK, sin pango ni cairo): paginas con operadores de
// dibujo, las 12 fuentes estandar del PDF (Helvetica, Times y Courier, que todo
// lector trae, asi que no se incrustan) con WinAnsiEncoding, e imagenes
// comprimidas con zlib. superficie_pdf.h lo conecta con el dibujo de FLTK.
namespace pdf {

// Fuentes estandar: familia * 4 + estilo.
enum Familia { HELVETICA = 0, COURIER = 1, TIMES = 2 };
enum Estilo { NORMAL = 0, NEGRITA = 1, CURSIVA = 2 };
inline int fuente(Familia f, int estilo) { return static_cast<int>(f) * 4 + (estilo & 3); }
const char* nombreFuente(int f);   // "Helvetica-Bold"...

// UTF-8 -> WinAnsi (cp1252). Lo que no existe ahi (chino, emoji, ✓) queda como '?'.
std::string aWinAnsi(const std::string& utf8);
unsigned char winAnsiDe(unsigned codigo);   // 0 si no esta

// Medidas en puntos para un tamano de letra dado.
double ancho(int fuente, const std::string& winAnsi, double tam);
double anchoCaracter(int fuente, unsigned char c, double tam);
double ascendente(int fuente, double tam);
double descendente(int fuente, double tam);   // positivo

// Numero con hasta 3 decimales y punto decimal siempre (no depende del locale).
std::string num(double v);

class Documento {
public:
    // Empieza una pagina nueva (en puntos: Carta = 612 x 792).
    void pagina(double ancho, double alto);
    int paginas() const { return static_cast<int>(paginas_.size()); }
    double altoPagina() const { return paginas_.empty() ? 0 : paginas_.back().alto; }

    // Operadores de la pagina actual, en el sistema del PDF (origen abajo a la izquierda).
    void op(const std::string& s);

    // Atajos de alto nivel (coordenadas del PDF).
    void colorRelleno(int r, int g, int b);
    void colorTrazo(int r, int g, int b);
    void texto(double x, double y, int fuente, double tam, const std::string& winAnsi);

    // Registra una imagen: rgb (canales 3) o gris (1), con transparencia opcional
    // (alfa de ancho*alto bytes). Devuelve el nombre para "/ImN Do".
    std::string imagen(const std::vector<unsigned char>& pixeles, int ancho, int alto, int canales,
                       const std::vector<unsigned char>& alfa = {});
    std::string nombreFuenteUsada(int fuente);   // "F3", y la marca como usada

    std::string titulo;

    std::string bytes() const;
    bool guardar(const std::string& ruta, std::string& error) const;

private:
    struct Pagina {
        double ancho, alto;
        std::string contenido;
    };
    struct Imagen {
        int ancho, alto, canales;
        std::string datos, alfa;   // comprimidos
    };
    std::vector<Pagina> paginas_;
    std::vector<Imagen> imagenes_;
    std::map<int, bool> fuentes_;
};

std::string cadena(const std::string& winAnsi);   // "(texto con \( escapes)"

}  // namespace pdf

#endif
