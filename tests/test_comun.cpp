#include <cstdlib>
#include "prueba.h"
#include <zlib.h>
#include <cmath>
#include <cstdlib>
#include "../src/comun/pdf.h"
#include "../src/comun/archivo.h"
#include "../src/comun/config.h"

static std::string dirTemporal() { return plataforma::crearDirTemporal("mi_ofimatica_prueba"); }

PRUEBA("archivo: rutas y extensiones") {
    CHECK_EQ(archivo::nombre("/a/b/c.odt"), std::string("c.odt"));
    CHECK_EQ(archivo::directorio("/a/b/c.odt"), std::string("/a/b"));
    CHECK_EQ(archivo::directorio("c.odt"), std::string("."));
    CHECK_EQ(archivo::extension("/a/b/C.ODT"), std::string("odt"));
    CHECK_EQ(archivo::extension("/a.b/sinext"), std::string(""));
    CHECK_EQ(archivo::extension("/a/.oculto"), std::string(""));
    CHECK_EQ(archivo::cambiarExtension("/a/b/c.txt", "odt"), std::string("/a/b/c.odt"));
    CHECK_EQ(archivo::cambiarExtension("/a.b/c", "odt"), std::string("/a.b/c.odt"));
}

PRUEBA("archivo: escribir, leer y borrar") {
    std::string d = dirTemporal() + "/sub/dir";
    CHECK(archivo::crearDirectorios(d));
    std::string r = d + "/x.bin";
    std::string datos("con\0nulo\n", 9);
    CHECK(archivo::escribir(r, datos));
    std::string leido;
    CHECK(archivo::leer(r, leido));
    CHECK_EQ(leido, datos);
    CHECK(!archivo::existe(r + ".tmp~"));   // el temporal se renombro
    CHECK(archivo::borrar(r));
    CHECK(!archivo::existe(r));
}

PRUEBA("config: valores y recientes") {
    std::string r = dirTemporal() + "/config.ini";
    {
        Config c(r);
        CHECK_EQ(c.entero("x.n", 7), 7);
        c.ponerEntero("x.n", 42);
        c.poner("x.s", "hola\nmundo");
        for (int i = 0; i < 12; i++) c.agregarReciente("/f" + std::to_string(i));
        c.agregarReciente("/f5");   // repetido: pasa al frente sin duplicarse
    }
    Config c(r);   // releer desde disco
    CHECK_EQ(c.entero("x.n", 0), 42);
    CHECK_EQ(c.texto("x.s"), std::string("hola mundo"));
    auto v = c.recientes();
    CHECK_EQ(static_cast<int>(v.size()), Config::MAX_RECIENTES);
    CHECK_EQ(v[0], std::string("/f5"));
    CHECK_EQ(v[1], std::string("/f11"));
    c.quitarReciente("/f5");
    CHECK_EQ(c.recientes()[0], std::string("/f11"));
}

PRUEBA("archivo: ruta absoluta") {
    CHECK_EQ(archivo::absoluta("/a/b.odt"), std::string("/a/b.odt"));
    std::string r = archivo::absoluta("./datos/x.ods");
#ifdef _WIN32
    CHECK(r.size() > 2 && r[1] == ':');   // "C:..."
#else
    CHECK(r[0] == '/');
#endif
    CHECK(r.size() > 12 && r.compare(r.size() - 12, 12, "/datos/x.ods") == 0);
}

// ---- PDF propio ------------------------------------------------------------------------

PRUEBA("pdf: UTF-8 a WinAnsi y medidas de las fuentes estandar") {
    CHECK_EQ(pdf::aWinAnsi("¿Ñandú?"), std::string("\xBF\xD1" "and\xFA?"));
    CHECK_EQ(pdf::aWinAnsi("€ — “x” • …"), std::string("\x80 \x97 \x93x\x94 \x95 \x85"));
    CHECK_EQ(pdf::aWinAnsi("✓中"), std::string("??"));                 // no estan en las fuentes estandar
    CHECK_EQ(pdf::aWinAnsi(std::string("a\xff" "b")), std::string("a?b"));   // UTF-8 roto
    CHECK_EQ(pdf::aWinAnsi("a\tb"), std::string("a b"));
    int helv = pdf::fuente(pdf::HELVETICA, pdf::NORMAL);
    CHECK(std::fabs(pdf::ancho(helv, "Hola", 12) - 24.672) < 1e-9);   // H 722 + o 556 + l 222 + a 556
    int cour = pdf::fuente(pdf::COURIER, pdf::NEGRITA);
    CHECK(std::fabs(pdf::ancho(cour, pdf::aWinAnsi("ñ—x"), 10) - 18) < 1e-9);   // monoespaciada: 600 cada una
    CHECK(pdf::ancho(pdf::fuente(pdf::HELVETICA, pdf::NEGRITA), "Hola", 12) > pdf::ancho(helv, "Hola", 12));
    CHECK_EQ(std::string(pdf::nombreFuente(pdf::fuente(pdf::TIMES, pdf::NEGRITA | pdf::CURSIVA))), std::string("Times-BoldItalic"));
    CHECK(std::fabs(pdf::ascendente(helv, 10) - 7.18) < 1e-9);
    CHECK_EQ(pdf::num(1.5), std::string("1.5"));
    CHECK_EQ(pdf::num(-2.25), std::string("-2.25"));
    CHECK_EQ(pdf::num(3), std::string("3"));
    CHECK_EQ(pdf::num(0.1234), std::string("0.123"));
    CHECK_EQ(pdf::num(-0.0001), std::string("0"));
    CHECK_EQ(pdf::cadena("a(b)\\\xF1"), std::string("(a\\(b\\)\\\\\\361)"));
}

PRUEBA("pdf: documento con paginas, texto e imagen") {
    pdf::Documento d;
    d.titulo = "Informe";
    d.pagina(612, 792);
    d.colorRelleno(255, 0, 0);
    d.op("10 10 100 50 re f");
    d.texto(72, 700, pdf::fuente(pdf::HELVETICA, pdf::NEGRITA), 14, pdf::aWinAnsi("Año (1)"));
    std::vector<unsigned char> px(4 * 2 * 3, 200), alfa(4 * 2, 128);
    std::string im = d.imagen(px, 4, 2, 3, alfa);
    CHECK_EQ(im, std::string("Im0"));
    d.op("q 40 0 0 20 100 100 cm /" + im + " Do Q");
    d.pagina(842, 595);
    d.texto(72, 500, pdf::fuente(pdf::TIMES, pdf::NORMAL), 12, "Dos");
    CHECK_EQ(d.paginas(), 2);
    std::string b = d.bytes();
    CHECK_EQ(b.substr(0, 9), std::string("%PDF-1.4\n"));
    CHECK_EQ(b.substr(b.size() - 6), std::string("%%EOF\n"));
    CHECK(b.find("/Count 2") != std::string::npos);
    CHECK(b.find("/BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding") != std::string::npos);
    CHECK(b.find("/BaseFont /Times-Roman") != std::string::npos);
    CHECK(b.find("/BaseFont /Courier") == std::string::npos);        // solo las fuentes usadas
    CHECK(b.find("/SMask") != std::string::npos);
    CHECK(b.find("/MediaBox [0 0 842 595]") != std::string::npos);
    CHECK(b.find("/Title (Informe)") != std::string::npos);
    // la tabla xref apunta al inicio de cada objeto
    size_t x = b.find("xref\n0 ");
    CHECK(x != std::string::npos);
    size_t total = std::strtoul(b.c_str() + x + 7, nullptr, 10);
    size_t linea = b.find('\n', x + 5) + 1 + 20;   // tras la entrada 0
    for (size_t i = 1; i < total; i++, linea += 20) {
        size_t pos = std::strtoul(b.c_str() + linea, nullptr, 10);
        CHECK_EQ(b.compare(pos, std::to_string(i).size() + 6, std::to_string(i) + " 0 obj"), 0);
    }
    size_t sx = b.find("startxref\n");
    CHECK_EQ(std::strtoul(b.c_str() + sx + 10, nullptr, 10), x);
    // el contenido de la primera pagina, descomprimido
    size_t obj = b.find("/Contents ");
    int nCont = std::atoi(b.c_str() + obj + 10);
    size_t ini = b.find(std::to_string(nCont) + " 0 obj\n");
    size_t largo = std::strtoul(b.c_str() + b.find("/Length ", ini) + 8, nullptr, 10);
    size_t datos = b.find("stream\n", ini) + 7;
    std::string sal(4096, '\0');
    uLongf n = sal.size();
    CHECK_EQ(uncompress(reinterpret_cast<Bytef*>(&sal[0]), &n, reinterpret_cast<const Bytef*>(b.data() + datos), largo), Z_OK);
    sal.resize(n);
    CHECK(sal.find("1 0 0 rg") != std::string::npos);
    CHECK(sal.find("/F1 14 Tf 72 700 Td (A\\361o \\(1\\)) Tj") != std::string::npos);
    CHECK(sal.find("/Im0 Do") != std::string::npos);
}

// ---- plataforma -------------------------------------------------------------------------

PRUEBA("plataforma: archivos con nombre UTF-8, carpetas y reemplazo") {
    std::string d = dirTemporal() + "/carpeta ñandú/sub";
    CHECK(archivo::crearDirectorios(d));
    CHECK(archivo::crearDirectorios(d));   // ya existe: no es error
    std::string r = d + "/Año «nuevo» — 1.txt";
    CHECK(archivo::escribir(r, "uno"));
    CHECK(archivo::escribir(r, "dos dos"));   // reemplaza aunque exista (en Windows rename no lo hace)
    std::string leido;
    CHECK(archivo::leer(r, leido));
    CHECK_EQ(leido, std::string("dos dos"));
    CHECK_EQ(archivo::tamano(r), 7LL);
    std::vector<std::string> v = plataforma::listar(d);
    CHECK_EQ(v.size(), static_cast<size_t>(1));
    if (!v.empty()) CHECK_EQ(v[0], std::string("Año «nuevo» — 1.txt"));
    CHECK(archivo::borrar(r));
    CHECK(!archivo::existe(r));
    CHECK(plataforma::listar(d).empty());
}

PRUEBA("plataforma: fechas, procesos y rutas") {
    std::tm t{};
    plataforma::tiempoUtc(86400 * 365, t);
    CHECK_EQ(t.tm_year, 71);
    CHECK_EQ(plataforma::desdeUtc(t), static_cast<std::time_t>(86400 * 365));
    CHECK(plataforma::procesoVivo(plataforma::pid()));
    CHECK(plataforma::igualesSinMayusculas("Casa", "cASA"));
    CHECK(!plataforma::igualesSinMayusculas("Casa", "Casas"));
    CHECK(!plataforma::rutaEjecutable().empty());
    CHECK(archivo::existe(plataforma::rutaEjecutable()));
    CHECK_EQ(archivo::nombre("a/b/c.odt"), std::string("c.odt"));
    CHECK_EQ(archivo::directorio("/a/b/c.odt"), std::string("/a/b"));
#ifdef _WIN32
    CHECK_EQ(archivo::nombre("C:\\Users\\Ana\\informe.ODT"), std::string("informe.ODT"));
    CHECK_EQ(archivo::directorio("C:\\Users\\informe.odt"), std::string("C:\\Users"));
    CHECK_EQ(archivo::directorio("C:/informe.odt"), std::string("C:/"));
    CHECK_EQ(archivo::absoluta("C:\\x.odt"), std::string("C:\\x.odt"));
#endif
}
