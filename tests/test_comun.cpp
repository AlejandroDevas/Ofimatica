#include <cstdlib>
#include <unistd.h>
#include "prueba.h"
#include "../src/comun/archivo.h"
#include "../src/comun/config.h"

static std::string dirTemporal() {
    char plantilla[] = "/tmp/mi_ofimatica_pruebaXXXXXX";
    const char* d = mkdtemp(plantilla);
    return d ? d : "/tmp";
}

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
    CHECK(r[0] == '/');
    CHECK(r.size() > 12 && r.compare(r.size() - 12, 12, "/datos/x.ods") == 0);
}
