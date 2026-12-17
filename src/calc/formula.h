#ifndef FORMULA_H
#define FORMULA_H

#include <functional>
#include <string>
#include <vector>

// Resultado de evaluar una celda o una expresion.
struct Valor {
    enum Tipo { VACIO, NUMERO, TEXTO, LOGICO, ERROR };
    Tipo tipo = VACIO;
    double num = 0;    // NUMERO, y LOGICO (1/0)
    std::string txt;   // TEXTO, o el codigo si es ERROR (#DIV/0!, #REF!...)

    static Valor numero(double n) { Valor v; v.tipo = NUMERO; v.num = n; return v; }
    static Valor texto(const std::string& t) { Valor v; v.tipo = TEXTO; v.txt = t; return v; }
    static Valor logico(bool b) { Valor v; v.tipo = LOGICO; v.num = b ? 1 : 0; return v; }
    static Valor error(const char* e) { Valor v; v.tipo = ERROR; v.txt = e; return v; }
    bool esError() const { return tipo == ERROR; }
};

// Referencia a una celda: "B3", "$B$3", "Hoja2!B3", "'Mis datos'!B3".
struct Ref {
    std::string hoja;   // vacio: la hoja de la formula
    int fila = 0, col = 0;
    bool absFila = false, absCol = false;
};

// Como se escriben los numeros y los argumentos.
struct Regional {
    bool comaDecimal = false;   // true: 3,5 y SUMA(A1;B1). false: 3.5 y SUMA(A1,B1) o SUMA(A1;B1)
    char separadorArgs() const { return comaDecimal ? ';' : ','; }
    char decimal() const { return comaDecimal ? ',' : '.'; }
    static Regional delSistema();   // segun LC_ALL / LC_NUMERIC / LANG
};

// Lo que la formula necesita de la hoja para evaluarse.
class ContextoFormula {
public:
    virtual ~ContextoFormula() {}
    // hoja: indice resuelto con indiceHoja(); -1 si no existe.
    virtual int indiceHoja(const std::string& nombre, int hojaActual) const = 0;
    virtual Valor valorCelda(int hoja, int fila, int col) = 0;
    // Recorre las celdas no vacias del rango (las vacias no importan a ninguna funcion).
    virtual void recorrerRango(int hoja, int f1, int c1, int f2, int c2,
                               const std::function<void(const Valor&)>& fn) = 0;
};

// Una formula compilada (sin el "=" inicial). Se compila una vez al escribirla
// y se evalua muchas veces.
class Formula {
public:
    static const int MAX_FILAS = 65536;
    static const int MAX_COLUMNAS = 1024;   // A..AMJ

    // Devuelve una formula invalida (ver error()) si el texto tiene errores de sintaxis.
    static Formula compilar(const std::string& texto, const Regional& reg);

    bool valida() const { return error_.empty(); }
    const std::string& error() const { return error_; }

    Valor evaluar(ContextoFormula& ctx, int hojaActual) const;

    // Rangos que lee la formula (una celda suelta es un rango de 1x1), para el
    // grafo de dependencias.
    struct Rango { std::string hoja; int f1, c1, f2, c2; };
    std::vector<Rango> referencias() const;

    // La formula desplazada (al copiar o rellenar): las referencias relativas se
    // mueven; las que caen fuera de la hoja quedan como #REF!.
    std::string desplazada(int df, int dc, const Regional& reg) const;
    // La formula tras insertar (n > 0) o eliminar (n < 0) filas o columnas desde
    // "desde" en la hoja "hoja". Las referencias sin hoja se ajustan solo si
    // sinHojaEsEsa (la formula esta en esa misma hoja). Lo eliminado queda #REF!.
    // La formula con las referencias a la hoja "viejo" (sin distinguir mayusculas)
    // apuntando a "nuevo"; las comillas se ponen si hacen falta.
    std::string conHojaRenombrada(const std::string& viejo, const std::string& nuevo, const Regional& reg) const;
    std::string conEstructura(bool filas, int desde, int n, const std::string& hoja, bool sinHojaEsEsa,
                              const Regional& reg) const;
    // Texto en la sintaxis del usuario, o en OpenFormula para ODS ("of:=SUM([.A1:.B2])").
    std::string texto(const Regional& reg) const;
    std::string openFormula() const;
    // Compila desde OpenFormula (lo que guarda LibreOffice en ODS).
    static Formula deOpenFormula(const std::string& of);

    // false si usa funciones o nombres que no conocemos (daria #NOMBRE?).
    bool todoConocido() const;
    bool esFecha() const;   // la formula es HOY(): se muestra como fecha

    // Nombres de celda y columna: (0,0) -> "A1", columna 27 -> "AB".
    static std::string nombreColumna(int col);
    static std::string nombreCelda(int fila, int col);
    static bool leerCelda(const std::string& s, int& fila, int& col);   // "B3" -> (2,1)

    struct Nodo;
private:
    std::vector<Nodo> nodos_;
    int raiz_ = -1;
    std::string error_;

    friend class Analizador;
    friend class Evaluador;
    friend class Impresor;
};

struct Formula::Nodo {
    enum Op { NUM, TXT, LOG, REF, RANGO, ERR, NEG, PCT, SUMA, RESTA, MULT, DIV, POT, CONCAT,
              IGUAL, DISTINTO, MENOR, MAYOR, MENORIG, MAYORIG, FUNC, PAREN };
    Op op = NUM;
    double num = 0;
    std::string txt;           // texto literal, nombre de funcion o codigo de error
    Ref a, b;                  // REF usa a; RANGO usa a y b
    int izq = -1, der = -1;    // operandos
    std::vector<int> args;     // FUNC
};

#endif
