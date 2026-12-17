#ifndef LIBRO_H
#define LIBRO_H

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "formula.h"

// Formato de una celda.
struct Formato {
    enum Tipo { GENERAL, NUMERO, PORCENTAJE, MONEDA, FECHA, TEXTO };
    enum Alineacion { AUTO, IZQUIERDA, CENTRO, DERECHA };
    Tipo tipo = GENERAL;
    int decimales = 2;
    Alineacion alineacion = AUTO;
    bool negrita = false;
    // colores como 0xRRGGBB; SIN_COLOR = el de siempre (fondo blanco, letra negra)
    static constexpr long SIN_COLOR = -1;
    long fondo = SIN_COLOR;
    long colorLetra = SIN_COLOR;
    enum Borde { ARRIBA = 1, ABAJO = 2, IZQ = 4, DER = 8 };
    int bordes = 0;   // lineas finas negras en esos lados

    bool operator==(const Formato& o) const {
        return tipo == o.tipo && decimales == o.decimales && alineacion == o.alineacion && negrita == o.negrita &&
               fondo == o.fondo && colorLetra == o.colorLetra && bordes == o.bordes;
    }
    bool operator!=(const Formato& o) const { return !(*this == o); }
};

// Modelo de la hoja de calculo (sin FLTK): un libro con varias hojas.
//
// Las celdas se guardan dispersas (solo las que tienen algo), asi una hoja de
// 65536 x 1024 no ocupa memoria si esta casi vacia. Las formulas se compilan al
// escribirlas y se recalculan solo cuando cambia algo de lo que dependen: el
// libro lleva un grafo de dependencias y marca "sucias" las celdas afectadas; se
// calculan al pedir su valor, sin recursion (una cadena de 10 000 celdas no
// agota la pila).
class Libro : public ContextoFormula {
public:
    static const int FILAS = Formula::MAX_FILAS;
    static const int COLUMNAS = Formula::MAX_COLUMNAS;
    static const int ANCHO_COLUMNA = 90;   // pixeles, por defecto

    Libro();

    Regional regional;

    // ---- hojas
    int hojas() const { return static_cast<int>(hojas_.size()); }
    const std::string& nombreHoja(int h) const { return hojas_[h].nombre; }
    int agregarHoja(const std::string& nombre = "");   // devuelve su indice
    bool renombrarHoja(int h, const std::string& nombre);   // false si el nombre ya existe o es vacio
    bool eliminarHoja(int h);                               // no se puede eliminar la ultima
    int buscarHoja(const std::string& nombre) const;        // -1 si no existe (sin distinguir mayusculas)
    void vaciar();                                          // una sola hoja vacia

    // ---- celdas
    const std::string& crudo(int h, int f, int c) const;   // lo que escribio el usuario
    void poner(int h, int f, int c, const std::string& texto);
    Valor valor(int h, int f, int c);
    std::string mostrar(int h, int f, int c);              // lo que se dibuja en la celda
    bool esFormula(int h, int f, int c) const;
    std::string errorDeFormula(int h, int f, int c) const; // sintaxis, para la barra de estado

    const Formato& formato(int h, int f, int c) const;
    void ponerFormato(int h, int f, int c, const Formato& fmt);

    int anchoColumna(int h, int c) const;
    void ponerAnchoColumna(int h, int c, int ancho);
    const std::map<int, int>& anchosColumnas(int h) const { return hojas_[h].anchos; }
    // La primera fila queda a la vista al bajar (se guarda en el archivo).
    bool filaFija(int h) const { return h >= 0 && h < hojas() && hojas_[h].filaFija; }
    void ponerFilaFija(int h, bool si) { if (h >= 0 && h < hojas()) hojas_[h].filaFija = si; }

    // ---- celdas combinadas: el rango se ve como una sola celda, la de arriba a la
    // izquierda (la unica con contenido)
    struct Combinada {
        int f1, c1, f2, c2;
        bool contiene(int f, int c) const { return f >= f1 && f <= f2 && c >= c1 && c <= c2; }
        bool toca(int a, int b, int p, int q) const { return f1 <= p && f2 >= a && c1 <= q && c2 >= b; }   // (a,b)-(p,q)
        bool operator==(const Combinada& o) const { return f1 == o.f1 && c1 == o.c1 && f2 == o.f2 && c2 == o.c2; }
    };
    const std::vector<Combinada>& combinadas(int h) const { return hojas_[h].combinadas; }
    const Combinada* combinadaEn(int h, int f, int c) const;   // nullptr si la celda no esta combinada
    // Combina el rango: separa las combinadas que toque y vacia todas las celdas
    // menos la primera (el formato se queda). false si es una sola celda.
    bool combinar(int h, int f1, int c1, int f2, int c2);
    int descombinar(int h, int f1, int c1, int f2, int c2);   // las que tocan el rango; cuantas
    // Agranda el rango hasta que no corte ninguna combinada.
    void ampliar(int h, int& f1, int& c1, int& f2, int& c2) const;

    // Ultima fila y columna con algo (-1 si la hoja esta vacia).
    void areaUsada(int h, int& ultimaFila, int& ultimaCol) const;
    size_t cantidadCeldas(int h) const { return hojas_[h].celdas.size(); }

    // Recorre las celdas con contenido o formato, ordenadas por fila y columna.
    void recorrer(int h, const std::function<void(int f, int c, const std::string& crudo, const Formato& fmt)>& fn) const;

    // ---- edicion por bloques (copiar, deshacer, ordenar)
    struct CeldaGuardada { int f, c; std::string crudo; Formato fmt; };
    std::vector<CeldaGuardada> copiarRango(int h, int f1, int c1, int f2, int c2) const;
    // Vacia el rango y pone las celdas guardadas (con su fila/columna absoluta).
    void restaurarRango(int h, int f1, int c1, int f2, int c2, const std::vector<CeldaGuardada>& celdas);
    // Ordena las filas f1..f2 (columnas c1..c2) por la columna clave.
    void ordenar(int h, int f1, int c1, int f2, int c2, int colClave, bool ascendente);
    // Rellena desde el rango origen hasta (hastaF, hastaC), hacia abajo o a la derecha
    // (o arriba / izquierda si queda antes). Una serie de numeros sigue el paso
    // (1, 2 -> 3, 4...); lo demas se repite, con las formulas desplazadas.
    void rellenar(int h, int f1, int c1, int f2, int c2, int hastaF, int hastaC);
    // Texto separado por tabuladores (lo que se muestra), para el portapapeles.
    std::string aTsv(int h, int f1, int c1, int f2, int c2);
    static std::vector<std::vector<std::string>> leerTsv(const std::string& texto);
    // Insertar o eliminar filas y columnas: mueve las celdas (y anchos) y ajusta las
    // formulas de todo el libro que apuntan a esa hoja. Devuelve cuantas celdas con
    // datos se perdieron (las que quedan fuera de la hoja al insertar).
    int insertarFilas(int h, int fila, int n) { return estructura(h, true, fila, n); }
    int eliminarFilas(int h, int fila, int n) { return estructura(h, true, fila, -n); }
    int insertarColumnas(int h, int col, int n) { return estructura(h, false, col, n); }
    int eliminarColumnas(int h, int col, int n) { return estructura(h, false, col, -n); }

    // Copia completa del libro (para deshacer cambios que tocan todo).
    struct Instantanea {
        struct HojaGuardada {
            std::string nombre;
            std::vector<CeldaGuardada> celdas;
            std::map<int, int> anchos;
            std::vector<Combinada> combinadas;
            bool filaFija = false;
        };
        std::vector<HojaGuardada> hojas;
    };
    Instantanea instantanea() const;
    void restaurar(const Instantanea& i);

    // "=A1+$B$2" desplazada df filas y dc columnas; el texto que no es formula queda igual.
    std::string desplazar(const std::string& texto, int df, int dc) const;

    // ---- texto
    bool esNumero(const std::string& s, double& out) const;   // "3,5", "1.234,5", "50%", "$1,200"
    std::string numeroATexto(double v, const Formato& fmt) const;
    std::string aCsv(int h, char separador = ',') const;
    // separador 0: se detecta (coma, punto y coma o tabulador). Devuelve las celdas
    // con datos que no entraron en la hoja.
    int deCsv(int h, const std::string& csv, char separador = 0);
    static std::string nombreCelda(int f, int c) { return Formula::nombreCelda(f, c); }

    // ---- ContextoFormula
    int indiceHoja(const std::string& nombre, int hojaActual) const override;
    Valor valorCelda(int h, int f, int c) override;
    void recorrerRango(int h, int f1, int c1, int f2, int c2, const std::function<void(const Valor&)>& fn) override;

private:
    enum Estado : uint8_t { LIMPIA, SUCIA, VISITANDO };
    struct Celda {
        std::string crudo;
        std::unique_ptr<Formula> formula;
        Valor valor;
        Formato fmt;
        Estado estado = LIMPIA;
    };
    struct Hoja {
        std::string nombre;
        std::unordered_map<uint32_t, Celda> celdas;
        std::map<int, int> anchos;
        std::vector<Combinada> combinadas;
        bool filaFija = false;
    };
    struct DepRango { int h, f1, c1, f2, c2; uint64_t formula; };

    std::vector<Hoja> hojas_;
    std::unordered_map<uint64_t, std::vector<uint64_t>> dependientes_;   // celda -> formulas que la leen
    // Rangos -> formula que los lee, indexados por bloques de filas: al cambiar una
    // celda solo se miran los rangos de su bloque, no todos los del libro. Los
    // rangos que cubren muchos bloques (A1:A65536) van aparte, que son pocos.
    static const int FILAS_BLOQUE = 256, MAX_BLOQUES = 16;
    std::unordered_map<uint64_t, std::vector<DepRango>> depBloques_;   // (hoja, bloque) -> rangos
    std::vector<DepRango> depGrandes_;
    std::unordered_map<uint64_t, std::vector<DepRango>> rangosDe_;     // formula -> sus rangos
    static uint64_t claveBloque(int h, int bloque) { return (static_cast<uint64_t>(h) << 32) | static_cast<uint32_t>(bloque); }
    void limpiarDependencias() { dependientes_.clear(); depBloques_.clear(); depGrandes_.clear(); rangosDe_.clear(); }

    static uint32_t clave(int f, int c) { return (static_cast<uint32_t>(f) << 10) | static_cast<uint32_t>(c); }
    static uint64_t claveG(int h, int f, int c) { return (static_cast<uint64_t>(h) << 32) | clave(f, c); }
    static void separar(uint64_t k, int& h, int& f, int& c) {
        h = static_cast<int>(k >> 32);
        f = static_cast<int>((k >> 10) & 0x3fffff);
        c = static_cast<int>(k & 0x3ff);
    }
    Celda* buscar(int h, int f, int c);
    const Celda* buscar(int h, int f, int c) const;
    static bool dentro(int f, int c) { return f >= 0 && c >= 0 && f < FILAS && c < COLUMNAS; }

    void registrar(int h, int f, int c, const Formula& fx);
    void desregistrar(int h, int f, int c, const Formula& fx);
    void invalidar(int h, int f, int c);       // marca sucios a todos los que dependen de la celda
    void asegurar(int h, int f, int c);        // calcula la celda y lo que necesite
    void precedentes(int h, int f, int c, std::vector<uint64_t>& out);
    void reconstruirDependencias();            // tras agregar, quitar o renombrar hojas
    void recorrerCeldas(int h, int f1, int c1, int f2, int c2, const std::function<void(int, int, Celda&)>& fn);
    std::string nombreLibre() const;
    int estructura(int h, bool filas, int desde, int n);
};

#endif
