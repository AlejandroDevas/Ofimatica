#include <chrono>
#include <cmath>
#include "prueba.h"
#include "../src/calc/libro.h"
#include "../src/calc/grafico_datos.h"
#include "../src/calc/busqueda.h"
#include <cstdio>
#include <algorithm>

static double num(Libro& l, int f, int c, int h = 0) { return l.valor(h, f, c).num; }
static std::string ver(Libro& l, int f, int c, int h = 0) { return l.mostrar(h, f, c); }

PRUEBA("formula: nombres de columna y celda") {
    CHECK_EQ(Formula::nombreColumna(0), std::string("A"));
    CHECK_EQ(Formula::nombreColumna(25), std::string("Z"));
    CHECK_EQ(Formula::nombreColumna(26), std::string("AA"));
    CHECK_EQ(Formula::nombreColumna(1023), std::string("AMJ"));
    int f, c;
    CHECK(Formula::leerCelda("ab12", f, c));
    CHECK_EQ(f, 11);
    CHECK_EQ(c, 27);
    CHECK(!Formula::leerCelda("AMK1", f, c));   // fuera de la hoja
}

PRUEBA("formula: operadores y precedencia") {
    Libro l;
    l.poner(0, 0, 0, "=2^3*2");      CHECK_EQ(num(l, 0, 0), 16.0);
    l.poner(0, 0, 0, "=-2^2");       CHECK_EQ(num(l, 0, 0), 4.0);
    l.poner(0, 0, 0, "=50%*10");     CHECK_EQ(num(l, 0, 0), 5.0);
    l.poner(0, 0, 0, "=1+2=3");      CHECK_EQ(ver(l, 0, 0), std::string("VERDADERO"));
    l.poner(0, 0, 0, "=\"a\"&1&\"b\""); CHECK_EQ(ver(l, 0, 0), std::string("a1b"));
    l.poner(0, 0, 0, "=\"abc\"<\"ABD\""); CHECK_EQ(ver(l, 0, 0), std::string("VERDADERO"));
    l.poner(0, 0, 0, "=3<>3");       CHECK_EQ(ver(l, 0, 0), std::string("FALSO"));
    l.poner(0, 0, 0, "=1.5e3");      CHECK_EQ(num(l, 0, 0), 1500.0);
}

PRUEBA("formula: funciones") {
    Libro l;
    for (int i = 0; i < 5; i++) l.poner(0, i, 0, std::to_string(i + 1));   // A1:A5 = 1..5
    l.poner(0, 5, 0, "hola");
    struct { const char* f; const char* esperado; } casos[] = {
        {"=SUMA(A1:A6)", "15"}, {"=SUM(A1:A3,10)", "16"}, {"=PROMEDIO(A1:A5)", "3"},
        {"=MAX(A1:A5)", "5"}, {"=MIN(A1:A5)", "1"}, {"=CONTAR(A1:A6)", "5"}, {"=CONTARA(A1:A6)", "6"},
        {"=SI(A1>0,\"pos\",\"neg\")", "pos"}, {"=IF(A1>9,1)", "FALSO"},
        {"=Y(A1>0,A2>0)", "VERDADERO"}, {"=O(A1>9,FALSO)", "FALSO"}, {"=NO(0)", "VERDADERO"},
        {"=REDONDEAR(2.456,2)", "2.46"}, {"=REDONDEAR(1234,-2)", "1200"}, {"=ABS(-3)", "3"},
        {"=CONCATENAR(\"x\",A1,\"y\")", "x1y"}, {"=LARGO(\"ñandú\")", "5"},
        {"=MAYUSC(\"abc\")", "ABC"}, {"=MINUSC(\"ABC\")", "abc"}, {"=RAIZ(16)", "4"},
        {"=ENTERO(-2.5)", "-3"}, {"=SUMAR.SI(A1:A5,\">2\")", "12"}, {"=CONTAR.SI(A1:A6,\"hola\")", "1"},
        {"=SUMAR.SI(A1:A5,\"<=2\",A1:A5)", "3"}, {"=TRUE()", "VERDADERO"},
    };
    for (auto& k : casos) {
        l.poner(0, 0, 3, k.f);
        CHECK_EQ(ver(l, 0, 3) + "  <- " + k.f, std::string(k.esperado) + "  <- " + k.f);
    }
    l.poner(0, 0, 3, "=HOY()");
    CHECK(num(l, 0, 3) > 46000);                  // despues de 2025
    CHECK(ver(l, 0, 3).find('/') != std::string::npos);   // se muestra como fecha
}

PRUEBA("formula: errores") {
    Libro l;
    struct { const char* f; const char* e; } casos[] = {
        {"=1/0", "#DIV/0!"}, {"=FOO(1)", "#NOMBRE?"}, {"=xyz", "#NOMBRE?"}, {"=\"a\"+1", "#VALOR!"},
        {"=RAIZ(-1)", "#NUM!"}, {"=1+", "#ERROR!"}, {"=(1", "#ERROR!"}, {"=SI(1)", "#VALOR!"},
        {"=Otra!A1", "#REF!"}, {"=A1:B2", "#VALOR!"},
    };
    for (auto& k : casos) {
        l.poner(0, 5, 5, k.f);
        CHECK_EQ(ver(l, 5, 5) + "  <- " + k.f, std::string(k.e) + "  <- " + k.f);
    }
    l.poner(0, 0, 0, "=1+");
    CHECK(!l.errorDeFormula(0, 0, 0).empty());
}

PRUEBA("formula: referencias, varias hojas y renombrar") {
    Libro l;
    int h2 = l.agregarHoja("Datos");
    l.poner(h2, 0, 0, "10");
    l.poner(0, 0, 0, "=Datos!A1*2");
    CHECK_EQ(num(l, 0, 0), 20.0);
    l.poner(h2, 0, 0, "7");                     // cambiar la otra hoja recalcula
    CHECK_EQ(num(l, 0, 0), 14.0);
    CHECK(l.renombrarHoja(h2, "Mis datos"));
    CHECK_EQ(l.crudo(0, 0, 0), std::string("='Mis datos'!A1*2"));
    CHECK_EQ(num(l, 0, 0), 14.0);
    CHECK(!l.renombrarHoja(0, "mis DATOS"));    // nombre repetido
    l.poner(0, 1, 0, "=SUMA('Mis datos'!A1:B5)");
    CHECK_EQ(num(l, 1, 0), 7.0);
    CHECK(l.eliminarHoja(h2));
    CHECK_EQ(ver(l, 0, 0), std::string("#REF!"));
    CHECK(!l.eliminarHoja(0));                  // la ultima hoja no se borra
}

PRUEBA("formula: recalculo incremental y ciclos") {
    Libro l;
    l.poner(0, 0, 0, "1");
    l.poner(0, 0, 1, "=A1+1");
    l.poner(0, 0, 2, "=B1+1");
    l.poner(0, 1, 0, "=SUMA(A1:C1)");
    CHECK_EQ(num(l, 1, 0), 6.0);
    l.poner(0, 0, 0, "10");
    CHECK_EQ(num(l, 0, 2), 12.0);
    CHECK_EQ(num(l, 1, 0), 33.0);
    // ciclo de tres
    l.poner(0, 5, 0, "=B6");
    l.poner(0, 5, 1, "=C6");
    l.poner(0, 5, 2, "=A6+1");
    CHECK_EQ(ver(l, 5, 0), std::string("#CICLO!"));
    CHECK_EQ(ver(l, 5, 2), std::string("#CICLO!"));
    l.poner(0, 5, 2, "3");
    CHECK_EQ(num(l, 5, 0), 3.0);
    // una celda que se suma a si misma por un rango
    l.poner(0, 9, 0, "=SUMA(A1:A10)");
    CHECK_EQ(ver(l, 9, 0), std::string("#CICLO!"));
}

PRUEBA("formula: desplazar al copiar") {
    Libro l;
    CHECK_EQ(l.desplazar("=A1+$B$1+C$2+$D3", 2, 1), std::string("=B3+$B$1+D$2+$D5"));
    CHECK_EQ(l.desplazar("=SUMA(A1:B2)", 1, 0), std::string("=SUMA(A2:B3)"));
    CHECK_EQ(l.desplazar("=A1", -1, 0), std::string("=#REF!"));
    CHECK_EQ(l.desplazar("texto", 5, 5), std::string("texto"));
}

PRUEBA("formula: OpenFormula") {
    Libro l;
    Formula f = Formula::compilar("SUMA(A1:B2;'Mi hoja'!C3)*2>=1", l.regional);
    CHECK_EQ(f.openFormula(), std::string("of:=SUM([.A1:.B2];[$'Mi hoja'.C3])*2>=1"));
    Formula g = Formula::deOpenFormula("of:=IF([.A1]>0;\"x\";TRUE())+[$Hoja2.B1:.B3]");
    CHECK(g.valida());
    CHECK_EQ(g.texto(l.regional), std::string("SI(A1>0,\"x\",VERDADERO)+Hoja2!B1:B3"));
}

PRUEBA("formula: regional con coma decimal") {
    Libro l;
    l.regional.comaDecimal = true;
    l.poner(0, 0, 0, "3,5");
    CHECK_EQ(num(l, 0, 0), 3.5);
    l.poner(0, 0, 1, "1.234,5");
    CHECK_EQ(num(l, 0, 1), 1234.5);
    l.poner(0, 0, 2, "=SUMA(A1;B1;0,5)");
    CHECK_EQ(num(l, 0, 2), 1238.5);
    CHECK_EQ(ver(l, 0, 2), std::string("1238,5"));
    Formato fmt;
    fmt.tipo = Formato::MONEDA;
    l.ponerFormato(0, 0, 2, fmt);
    CHECK_EQ(ver(l, 0, 2), std::string("$1.238,50"));
}

PRUEBA("formula: numeros escritos y formatos") {
    Libro l;
    double d;
    CHECK(l.esNumero("1,234,567.5", d)); CHECK_EQ(d, 1234567.5);
    CHECK(!l.esNumero("1,5", d));        // con punto decimal, "1,5" no es numero
    CHECK(l.esNumero("-$12", d));        CHECK_EQ(d, -12.0);
    CHECK(!l.esNumero("nan", d));
    CHECK(!l.esNumero("12abc", d));
    l.poner(0, 0, 0, "50%");
    CHECK_EQ(num(l, 0, 0), 0.5);
    CHECK_EQ(l.formato(0, 0, 0).tipo, Formato::PORCENTAJE);
    CHECK_EQ(ver(l, 0, 0), std::string("50%"));
    l.poner(0, 1, 0, "'0012");
    CHECK_EQ(ver(l, 1, 0), std::string("0012"));
    CHECK_EQ(l.valor(0, 1, 0).tipo, Valor::TEXTO);
    Formato fmt;
    fmt.tipo = Formato::NUMERO;
    fmt.decimales = 1;
    l.poner(0, 2, 0, "=1234567/3");
    l.ponerFormato(0, 2, 0, fmt);
    CHECK_EQ(ver(l, 2, 0), std::string("411,522.3"));
}

PRUEBA("formula: ordenar y restaurar") {
    Libro l;
    const char* datos[] = {"pera", "3", "manzana", "1", "uva", "2"};
    for (int i = 0; i < 3; i++) { l.poner(0, i, 0, datos[2 * i]); l.poner(0, i, 1, datos[2 * i + 1]); }
    l.poner(0, 0, 2, "=B1*10");
    auto antes = l.copiarRango(0, 0, 0, 2, 2);
    l.ordenar(0, 0, 0, 2, 2, 1, true);
    CHECK_EQ(l.crudo(0, 0, 0), std::string("manzana"));
    CHECK_EQ(l.crudo(0, 2, 0), std::string("pera"));
    CHECK_EQ(l.crudo(0, 2, 2), std::string("=B3*10"));   // la formula viaja con su fila
    CHECK_EQ(num(l, 2, 2), 30.0);
    l.restaurarRango(0, 0, 0, 2, 2, antes);
    CHECK_EQ(l.crudo(0, 0, 0), std::string("pera"));
    CHECK_EQ(l.crudo(0, 0, 2), std::string("=B1*10"));
}

PRUEBA("formula: CSV con punto y coma y celdas lejanas") {
    Libro l;
    CHECK_EQ(l.deCsv(0, "a;b;c\n1;2;3\n"), 0);
    CHECK_EQ(l.crudo(0, 1, 2), std::string("3"));
    l.poner(0, 100, 30, "lejos");   // AE101
    int f, c;
    l.areaUsada(0, f, c);
    CHECK_EQ(f, 100);
    CHECK_EQ(c, 30);
}

PRUEBA("formula: rendimiento de una cadena de 10000 celdas") {
    Libro l;
    l.poner(0, 0, 0, "1");
    for (int i = 1; i < 10000; i++) l.poner(0, i, 0, "=A" + std::to_string(i) + "+1");
    l.poner(0, 0, 1, "=SUMA(A1:A10000)");
    auto t0 = std::chrono::steady_clock::now();
    CHECK_EQ(num(l, 0, 1), 50005000.0);
    l.poner(0, 0, 0, "2");   // cambia el principio de la cadena: todo se recalcula
    CHECK_EQ(num(l, 9999, 0), 10001.0);
    CHECK_EQ(num(l, 0, 1), 50015000.0);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("    [cadena de 10000 celdas: %.1f ms para dos recalculos completos]\n", ms);
    CHECK(ms < 2000);
}

PRUEBA("formula: rellenar series, repeticiones y formulas") {
    Libro l;
    l.poner(0, 0, 0, "1");
    l.poner(0, 1, 0, "3");
    l.rellenar(0, 0, 0, 1, 0, 4, 0);
    CHECK_EQ(l.crudo(0, 4, 0), std::string("9"));
    l.poner(0, 0, 1, "lunes");
    l.rellenar(0, 0, 1, 0, 1, 2, 1);
    CHECK_EQ(l.crudo(0, 2, 1), std::string("lunes"));
    l.poner(0, 0, 2, "=A1*2");
    l.rellenar(0, 0, 2, 0, 2, 3, 2);
    CHECK_EQ(l.crudo(0, 3, 2), std::string("=A4*2"));
    CHECK_EQ(num(l, 3, 2), 14.0);
    l.poner(0, 10, 0, "5");
    l.rellenar(0, 10, 0, 10, 0, 10, 2);   // a la derecha, un solo numero: se repite
    CHECK_EQ(l.crudo(0, 10, 2), std::string("5"));
}

PRUEBA("formula: TSV del portapapeles") {
    auto t = Libro::leerTsv("a\tb\n\"con\ttab\"\t2\r\n");
    CHECK_EQ(t.size(), static_cast<size_t>(2));
    CHECK_EQ(t[1][0], std::string("con\ttab"));
    CHECK_EQ(t[1][1], std::string("2"));
    Libro l;
    l.poner(0, 0, 0, "x");
    l.poner(0, 0, 1, "=1+1");
    CHECK_EQ(l.aTsv(0, 0, 0, 100, 100), std::string("x\t2\n"));
}

PRUEBA("grafico: datos de un rango con encabezados y etiquetas") {
    Libro l;
    const char* t[4][3] = {{"Mes", "Ventas", "Gastos"}, {"Ene", "10", "4"}, {"Feb", "20", "=B3/2"}, {"Mar", "15", "x"}};
    for (int f = 0; f < 4; f++) for (int c = 0; c < 3; c++) l.poner(0, f, c, t[f][c]);
    DatosGrafico d = DatosGrafico::deRango(l, 0, 0, 0, 1000, 1000);
    CHECK_EQ(d.error, std::string(""));
    CHECK_EQ(d.etiquetas.size(), static_cast<size_t>(3));
    CHECK_EQ(d.etiquetas[1], std::string("Feb"));
    CHECK_EQ(d.series.size(), static_cast<size_t>(2));
    CHECK_EQ(d.series[1].nombre, std::string("Gastos"));
    CHECK_EQ(d.series[1].valores[1], 10.0);
    CHECK_EQ(d.series[1].valores[2], 0.0);   // texto cuenta como 0
    DatosGrafico v = DatosGrafico::deRango(l, 0, 0, 0, 3, 0);
    CHECK(!v.error.empty());
    double a, b, p;
    escalaEje(3, 87, a, b, p);
    CHECK_EQ(a, 0.0); CHECK_EQ(b, 100.0); CHECK_EQ(p, 20.0);
    escalaEje(-12, 30, a, b, p);
    CHECK_EQ(a, -20.0); CHECK_EQ(b, 30.0); CHECK_EQ(p, 10.0);
}

PRUEBA("formula: funciones de busqueda, fecha, texto y redondeo") {
    Libro l;
    const char* tabla[4][2] = {{"pera", "10"}, {"manzana", "20"}, {"uva", "30"}, {"kiwi", ""}};
    for (int f = 0; f < 4; f++) { l.poner(0, f, 0, tabla[f][0]); l.poner(0, f, 1, tabla[f][1]); }
    for (int f = 0; f < 4; f++) l.poner(0, f, 3, std::to_string((f + 1) * 100));   // D1:D4 = 100..400
    l.poner(0, 0, 4, "a"); l.poner(0, 1, 4, "b"); l.poner(0, 2, 4, "c"); l.poner(0, 3, 4, "d");
    struct { const char* f; const char* esperado; } casos[] = {
        {"=BUSCARV(\"MANZANA\",A1:B4,2,FALSO)", "20"},
        {"=VLOOKUP(\"kiwi\",A1:B4,2,0)", "0"},
        {"=BUSCARV(\"mango\",A1:B4,2,FALSO)", "#N/A"},
        {"=BUSCARV(\"pera\",A1:B4,3,FALSO)", "#REF!"},
        {"=BUSCARV(250,D1:E4,2)", "b"},          // aproximado: el ultimo <= 250
        {"=BUSCARV(50,D1:E4,2)", "#N/A"},
        {"=SI.ERROR(1/0,\"nada\")", "nada"},
        {"=IFERROR(5,0)", "5"},
        {"=DIA(FECHA(2024,2,29))", "29"},
        {"=MES(FECHA(2024,14,1))", "2"},         // el mes 14 es febrero del año siguiente
        {"=A\xC3\x91O(FECHA(2024,14,1))", "2025"},
        {"=a\xC3\xB1o(FECHA(2000,1,1))", "2000"},  // en minusculas tambien
        {"=YEAR(45000)", "2023"},
        {"=FECHA(2024,3,0)-FECHA(2024,2,1)", "28"},
        {"=IZQUIERDA(\"camión\",5)", "camió"},
        {"=DERECHA(\"camión\",3)", "ión"},
        {"=LEFT(\"hola\")", "h"},
        {"=EXTRAE(\"ñandú feliz\",2,4)", "andú"},
        {"=ESPACIOS(\"  mucho   espacio  \")", "mucho espacio"},
        {"=REDONDEAR.MAS(2.121,2)", "2.13"},
        {"=REDONDEAR.MENOS(-2.129,2)", "-2.12"},
        {"=ROUNDUP(1234,-2)", "1300"},
    };
    for (auto& k : casos) {
        l.poner(0, 10, 0, k.f);
        CHECK_EQ(ver(l, 10, 0) + "  <- " + k.f, std::string(k.esperado) + "  <- " + k.f);
    }
    l.poner(0, 10, 0, "=FECHA(2024,12,25)");
    CHECK_EQ(ver(l, 10, 0), std::string("25/12/2024"));   // se muestra como fecha
    l.poner(0, 10, 0, "=AHORA()");
    CHECK(num(l, 10, 0) > 46000);
}

PRUEBA("formula: insertar y eliminar filas y columnas") {
    Libro l;
    for (int f = 0; f < 5; f++) l.poner(0, f, 0, std::to_string(f + 1));   // A1:A5 = 1..5
    l.poner(0, 0, 2, "=SUMA(A1:A5)");
    l.poner(0, 1, 2, "=A4*10");
    l.poner(0, 2, 2, "=$A$5");
    int h2 = l.agregarHoja("Otra");
    l.poner(h2, 0, 0, "=Hoja1!A5+Hoja1!C1");
    l.poner(h2, 1, 0, "=A1");                  // misma hoja: no se toca

    CHECK_EQ(l.insertarFilas(0, 2, 2), 0);     // dos filas antes de la fila 3
    CHECK_EQ(l.crudo(0, 6, 0), std::string("5"));
    CHECK_EQ(l.crudo(0, 0, 2), std::string("=SUMA(A1:A7)"));   // el rango crece
    CHECK_EQ(l.crudo(0, 1, 2), std::string("=A6*10"));
    CHECK_EQ(l.crudo(0, 4, 2), std::string("=$A$7"));         // tambien las absolutas
    CHECK_EQ(l.crudo(h2, 0, 0), std::string("=Hoja1!A7+Hoja1!C1"));
    CHECK_EQ(l.crudo(h2, 1, 0), std::string("=A1"));
    CHECK_EQ(num(l, 0, 2), 15.0);

    CHECK_EQ(l.eliminarFilas(0, 5, 1), 0);     // borra la fila 6 (el 4)
    CHECK_EQ(l.crudo(0, 1, 2), std::string("=#REF!*10"));
    CHECK_EQ(ver(l, 1, 2), std::string("#REF!"));
    CHECK_EQ(l.crudo(0, 0, 2), std::string("=SUMA(A1:A6)"));
    CHECK_EQ(num(l, 0, 2), 11.0);

    l.ponerAnchoColumna(0, 2, 150);
    l.insertarColumnas(0, 0, 1);               // una columna antes de A
    CHECK_EQ(l.crudo(0, 0, 3), std::string("=SUMA(B1:B6)"));
    CHECK_EQ(l.anchoColumna(0, 3), 150);
    CHECK_EQ(l.crudo(h2, 0, 0), std::string("=Hoja1!B6+Hoja1!D1"));
    l.eliminarColumnas(0, 1, 1);               // borra B (los numeros)
    CHECK_EQ(ver(l, 0, 2), std::string("#REF!"));
    CHECK_EQ(l.anchoColumna(0, 2), 150);

    // insertar al final empuja celdas fuera de la hoja: se cuentan
    Libro m;
    m.poner(0, Libro::FILAS - 1, 0, "borde");
    CHECK_EQ(m.insertarFilas(0, 0, 1), 1);

    // deshacer con una instantanea
    Libro k;
    k.poner(0, 0, 0, "x");
    k.poner(0, 1, 0, "=A1");
    auto ins = k.instantanea();
    k.eliminarFilas(0, 0, 1);
    k.restaurar(ins);
    CHECK_EQ(k.crudo(0, 1, 0), std::string("=A1"));
    CHECK_EQ(ver(k, 1, 0), std::string("x"));
}

PRUEBA("busqueda: buscar y reemplazar en el libro") {
    Libro l;
    l.poner(0, 0, 0, "Pan");
    l.poner(0, 0, 1, "12.5");
    l.poner(0, 1, 0, "Panela");
    l.poner(0, 1, 1, "=B1*2");
    l.poner(0, 2, 0, "ÁRBOL de pan");
    Formato m; m.tipo = Formato::MONEDA;
    l.ponerFormato(0, 0, 1, m);
    int h2 = l.agregarHoja("Otra");
    l.poner(h2, 0, 0, "pan dulce");

    busqueda::Opciones o;
    o.texto = "pan";
    busqueda::Posicion r;
    bool vuelta;
    CHECK(busqueda::siguiente(l, o, {0, 0, 0}, false, r, vuelta));
    CHECK_EQ(r.f, 1); CHECK_EQ(r.c, 0); CHECK(!vuelta);
    CHECK(busqueda::siguiente(l, o, r, false, r, vuelta));
    CHECK_EQ(r.f, 2);
    CHECK(busqueda::siguiente(l, o, r, false, r, vuelta));   // da la vuelta: A1
    CHECK_EQ(r.f, 0); CHECK(vuelta);
    CHECK(busqueda::siguiente(l, o, {0, 0, 0}, true, r, vuelta));   // hacia atras desde A1: A3
    CHECK_EQ(r.f, 2); CHECK(vuelta);
    o.todasLasHojas = true;
    CHECK(busqueda::siguiente(l, o, {0, 2, 0}, false, r, vuelta));
    CHECK_EQ(r.h, h2);
    o.todasLasHojas = false;

    o.texto = "árbol";                                  // acentos sin distinguir mayusculas
    CHECK(busqueda::coincide(l, o, 0, 2, 0));
    o.mayusculas = true;
    CHECK(!busqueda::coincide(l, o, 0, 2, 0));
    o.mayusculas = false;
    o.texto = "pan"; o.celdaEntera = true;
    CHECK(busqueda::coincide(l, o, 0, 0, 0));
    CHECK(!busqueda::coincide(l, o, 0, 1, 0));
    o.celdaEntera = false;

    o.texto = "$12";                                    // se busca lo que se ve
    CHECK(busqueda::coincide(l, o, 0, 0, 1));
    o.texto = "B1";
    CHECK(!busqueda::coincide(l, o, 0, 1, 1));
    o.enFormulas = true;                                // o lo escrito
    CHECK(busqueda::coincide(l, o, 0, 1, 1));

    // reemplazar: sin "en formulas" no se tocan las formulas
    busqueda::Opciones q;
    q.texto = "2";
    int celdas;
    CHECK_EQ(busqueda::reemplazarTodo(l, q, 0, "3", celdas), 1);
    CHECK_EQ(l.crudo(0, 0, 1), std::string("13.5"));
    CHECK_EQ(l.crudo(0, 1, 1), std::string("=B1*2"));
    CHECK_EQ(num(l, 1, 1), 27.0);
    q.texto = "PAN";
    CHECK_EQ(busqueda::reemplazarTodo(l, q, 0, "trigo", celdas), 3);
    CHECK_EQ(celdas, 3);
    CHECK_EQ(l.crudo(0, 1, 0), std::string("trigoela"));
    CHECK_EQ(l.crudo(0, 2, 0), std::string("ÁRBOL de trigo"));
    CHECK_EQ(l.crudo(h2, 0, 0), std::string("pan dulce"));   // la otra hoja no
    q.enFormulas = true;
    q.texto = "B1";
    CHECK_EQ(busqueda::reemplazarTodo(l, q, 0, "(B1+1)", celdas), 1);
    CHECK_EQ(num(l, 1, 1), 29.0);
    q.texto = "aa"; q.enFormulas = false;                // sin solaparse: "aaaa" -> 2
    l.poner(0, 5, 0, "aaaa");
    CHECK_EQ(busqueda::reemplazarTodo(l, q, 0, "a", celdas), 2);
    CHECK_EQ(l.crudo(0, 5, 0), std::string("aa"));
}

PRUEBA("rendimiento: muchas formulas de rango (sumas moviles)") {
    Libro l;
    const int N = 5000;
    auto t0 = std::chrono::steady_clock::now();
    for (int f = 0; f < N; f++) l.poner(0, f, 0, std::to_string(f));
    for (int f = 0; f < N; f++) l.poner(0, f, 1, "=SUMA(A" + std::to_string(f + 1) + ":A" + std::to_string(f + 10) + ")");
    l.poner(0, 0, 2, "=SUMA(B1:B5000)");
    double total = 0;   // cada A(f) entra en hasta 10 sumas (menos al principio)
    for (int f = 0; f < N; f++) total += f * std::min(10, f + 1);
    CHECK_EQ(num(l, 0, 2), total);
    auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 300; i++) {
        l.poner(0, (i * 37) % N, 0, std::to_string(i));
        num(l, 0, 2);
    }
    auto t2 = std::chrono::steady_clock::now();
    for (int f = 0; f < N; f += 2) l.poner(0, f, 1, "");   // borrar la mitad de las formulas
    auto t3 = std::chrono::steady_clock::now();
    auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    std::cerr << "    [5000 sumas moviles: cargar " << ms(t0, t1) << " ms, 300 cambios " << ms(t1, t2)
              << " ms, borrar 2500 " << ms(t2, t3) << " ms]\n";
    // el resultado tiene que seguir bien: B2 = A2..A11
    double esperado = 0;
    for (int f = 1; f <= 10; f++) esperado += l.valor(0, f, 0).num;
    CHECK_EQ(num(l, 1, 1), esperado);
}

PRUEBA("hojas: renombrar no toca textos ni otros nombres parecidos") {
    Libro l;
    int a = l.agregarHoja("Datos");
    l.agregarHoja("MisDatos");
    l.poner(a, 0, 0, "5");
    l.poner(a + 1, 0, 0, "7");
    l.poner(0, 0, 0, "=Datos!A1+MisDatos!A1");
    l.poner(0, 1, 0, "=datos!A1*2");                       // en minusculas
    l.poner(0, 2, 0, "=\"Datos!\"&Datos!A1");               // el texto entre comillas no se toca
    l.poner(0, 3, 0, "=SUMA(Datos!A1:A3)");
    CHECK(l.renombrarHoja(a, "Ventas 2024"));
    CHECK_EQ(l.crudo(0, 0, 0), std::string("='Ventas 2024'!A1+MisDatos!A1"));
    CHECK_EQ(l.crudo(0, 1, 0), std::string("='Ventas 2024'!A1*2"));
    CHECK_EQ(l.crudo(0, 2, 0), std::string("=\"Datos!\"&'Ventas 2024'!A1"));
    CHECK_EQ(l.crudo(0, 3, 0), std::string("=SUMA('Ventas 2024'!A1:A3)"));
    CHECK_EQ(num(l, 0, 0), 12.0);
    CHECK_EQ(ver(l, 2, 0), std::string("Datos!5"));
    l.poner(a, 0, 0, "10");                                 // las dependencias siguen vivas
    CHECK_EQ(num(l, 1, 0), 20.0);
}

PRUEBA("formulas con numeros enormes no desbordan (long de 32 bits en Windows)") {
    Libro l;
    l.poner(0, 0, 0, "=FECHA(1E+300,1,1)");
    l.poner(0, 0, 1, "=EXTRAE(\"hola\",1,1E+300)");
    l.poner(0, 0, 2, "=IZQUIERDA(\"hola\",3000000000)");
    l.poner(0, 0, 3, "=DIA(1E+300)");
    CHECK_EQ(l.mostrar(0, 0, 1), std::string("hola"));
    CHECK_EQ(l.mostrar(0, 0, 2), std::string("hola"));
    CHECK(!l.mostrar(0, 0, 0).empty());
    CHECK(!l.mostrar(0, 0, 3).empty());
}
