#ifndef HOJA_H
#define HOJA_H

#include <string>
#include <vector>

// Resultado de evaluar una celda.
struct Valor {
    enum Tipo { VACIO, NUMERO, TEXTO, ERROR };
    Tipo tipo = VACIO;
    double num = 0;
    std::string txt;   // texto de la celda, o el mensaje si es ERROR (#DIV/0!, #REF!...)
};

// Modelo de la hoja: una cuadricula fija de FILAS x COLUMNAS celdas.
// No sabe nada de ventanas; solo guarda lo que el usuario escribio ("crudo"),
// evalua formulas y convierte desde/hacia CSV.
class Hoja {
public:
    static const int FILAS = 200;
    static const int COLUMNAS = 26;   // A..Z

    Hoja();

    const std::string& crudo(int fila, int col) const;      // lo que escribio el usuario
    void poner(int fila, int col, const std::string& texto);
    void vaciar();

    Valor valor(int fila, int col) const;                    // evaluado (con cache)
    std::string mostrar(int fila, int col) const;            // lo que se dibuja en la celda

    // CSV (comas, comillas dobles). Las formulas se guardan como texto: =SUMA(A1:A3)
    std::string aCsv() const;
    // Reemplaza toda la hoja. Devuelve cuantas celdas con datos no cupieron (0 = todo bien).
    int deCsv(const std::string& csv);

    static std::string nombreCelda(int fila, int col);       // "A1", "C12"
    static bool esNumero(const std::string& s, double& out);

private:
    std::vector<std::string> celdas_;
    mutable std::vector<Valor> cache_;
    mutable std::vector<char> estado_;   // 0 sin calcular, 1 calculando (detecta ciclos), 2 listo
    mutable int profundidad_;

    static int indice(int fila, int col) { return fila * COLUMNAS + col; }
    void invalidar();
    Valor calcular(int fila, int col) const;
};

#endif
