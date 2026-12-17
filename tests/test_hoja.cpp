#include "prueba.h"
#include "../src/calc/libro.h"

// Una hoja suelta: la hoja 0 de un libro.
struct Hoja {
    Libro l;
    void poner(int f, int c, const std::string& t) { l.poner(0, f, c, t); }
    Valor valor(int f, int c) { return l.valor(0, f, c); }
    std::string mostrar(int f, int c) { return l.mostrar(0, f, c); }
    const std::string& crudo(int f, int c) { return l.crudo(0, f, c); }
    std::string aCsv() { return l.aCsv(0); }
    int deCsv(const std::string& s) { return l.deCsv(0, s); }
};

PRUEBA("hoja: numeros y texto") {
    Hoja h;
    h.poner(0, 0, "12");
    h.poner(0, 1, "hola");
    CHECK_EQ(h.valor(0, 0).tipo, Valor::NUMERO);
    CHECK_EQ(h.valor(0, 0).num, 12.0);
    CHECK_EQ(h.valor(0, 1).tipo, Valor::TEXTO);
    CHECK_EQ(h.mostrar(0, 1), std::string("hola"));
    CHECK_EQ(h.valor(5, 5).tipo, Valor::VACIO);
}

PRUEBA("hoja: aritmetica y precedencia") {
    Hoja h;
    h.poner(0, 0, "=1+2*3");
    CHECK_EQ(h.valor(0, 0).num, 7.0);
    h.poner(0, 0, "=(1+2)*3");
    CHECK_EQ(h.valor(0, 0).num, 9.0);
    h.poner(0, 0, "=-2+10/4");
    CHECK_EQ(h.valor(0, 0).num, 0.5);
}

PRUEBA("hoja: referencias y funciones") {
    Hoja h;
    h.poner(0, 0, "1");
    h.poner(1, 0, "2");
    h.poner(2, 0, "3");
    h.poner(3, 0, "=SUMA(A1:A3)");
    CHECK_EQ(h.valor(3, 0).num, 6.0);
    h.poner(3, 1, "=PROMEDIO(A1:A3)");
    CHECK_EQ(h.valor(3, 1).num, 2.0);
    h.poner(3, 2, "=MAX(A1:A3)*MIN(A1:A3)");
    CHECK_EQ(h.valor(3, 2).num, 3.0);
    h.poner(0, 0, "10");   // cambiar un precedente actualiza los dependientes
    CHECK_EQ(h.valor(3, 0).num, 15.0);
}

PRUEBA("hoja: errores") {
    Hoja h;
    h.poner(0, 0, "=1/0");
    CHECK_EQ(h.mostrar(0, 0), std::string("#DIV/0!"));
    h.poner(0, 1, "=A1+1");                 // el error se propaga
    CHECK_EQ(h.mostrar(0, 1), std::string("#DIV/0!"));
    h.poner(1, 0, "=FOO(1)");
    CHECK_EQ(h.mostrar(1, 0), std::string("#NOMBRE?"));
    h.poner(2, 0, "=1+");
    CHECK_EQ(h.valor(2, 0).tipo, Valor::ERROR);
}

PRUEBA("hoja: ciclos") {
    Hoja h;
    h.poner(0, 0, "=B1");
    h.poner(0, 1, "=A1");
    CHECK_EQ(h.valor(0, 0).tipo, Valor::ERROR);
    CHECK_EQ(h.valor(0, 1).tipo, Valor::ERROR);
    h.poner(0, 1, "5");                     // romper el ciclo
    CHECK_EQ(h.valor(0, 0).num, 5.0);
}

PRUEBA("hoja: CSV ida y vuelta") {
    Hoja h;
    h.poner(0, 0, "nombre");
    h.poner(0, 1, "con, coma");
    h.poner(1, 0, "dice \"hola\"");
    h.poner(1, 1, "=SUMA(A1:A2)");
    std::string csv = h.aCsv();
    Hoja g;
    CHECK_EQ(g.deCsv(csv), 0);
    CHECK_EQ(g.crudo(0, 1), std::string("con, coma"));
    CHECK_EQ(g.crudo(1, 0), std::string("dice \"hola\""));
    CHECK_EQ(g.crudo(1, 1), std::string("=SUMA(A1:A2)"));
    CHECK_EQ(g.aCsv(), csv);
}

PRUEBA("hoja: CSV con BOM y CRLF") {
    Hoja h;
    h.deCsv("\xEF\xBB\xBF" "a,b\r\n1,2\r\n");
    CHECK_EQ(h.crudo(0, 0), std::string("a"));
    CHECK_EQ(h.crudo(1, 1), std::string("2"));
}
