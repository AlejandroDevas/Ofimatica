// Archivos de muestra para validar con LibreOffice (lo usa scripts/validar_libreoffice.sh).
//
//   muestras generar DIR     escribe DIR/muestra.odt, .ods y .odp
//   muestras comprobar DIR   lee lo que LibreOffice hizo con ellos y revisa que
//                            el contenido siga igual:
//                              DIR/odf/muestra.odt|ods|odp   (abiertos y guardados por LibreOffice)
//                              DIR/ooxml/muestra.docx|xlsx|pptx (convertidos a Office)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include "../src/calc/formatos_calc.h"
#include "../src/presenta/formatos_presenta.h"
#include "../src/texto/formatos_texto.h"

using namespace estilo;

namespace {

int fallos = 0;

void revisar(bool ok, const std::string& que) {
    std::printf("  %s %s\n", ok ? "bien " : "FALLO", que.c_str());
    if (!ok) fallos++;
}

DocTexto texto() {
    DocTexto d;
    d.agregar("Informe mensual", TITULO1, 0);
    d.agregar("\n", TITULO1, 0);
    d.agregar("Texto normal con ", NORMAL, 0);
    d.agregar("negrita", NORMAL, NEGRITA);
    d.agregar(" y ", NORMAL, 0);
    d.agregar("cursiva", NORMAL, CURSIVA);
    d.agregar(", eñes y acentos: árbol.", NORMAL, 0);
    d.agregar("\n", NORMAL, 0);
    d.agregar("Un subtítulo", TITULO2, 0);
    d.agregar("\n", TITULO2, 0);
    d.agregar(VINETA, NORMAL, 0);
    d.agregar("primer punto", NORMAL, 0);
    d.agregar("\n", NORMAL, 0);
    d.agregar(VINETA, NORMAL, 0);
    d.agregar("segundo punto", NORMAL, 0);
    return d;
}

void libro(Libro& l) {
    l.poner(0, 0, 0, "Producto");
    l.poner(0, 0, 1, "Precio");
    l.poner(0, 1, 0, "Pan");
    l.poner(0, 1, 1, "12.5");
    l.poner(0, 2, 0, "Leche");
    l.poner(0, 2, 1, "20");
    l.poner(0, 3, 0, "Total");
    l.poner(0, 3, 1, "=SUMA(B2:B3)");
    l.poner(0, 4, 1, "=BUSCARV(\"Leche\",A2:B3,2,0)");
    l.poner(0, 5, 1, "=REDONDEAR(PROMEDIO(B2:B3),1)");
    l.poner(0, 6, 0, "=MAYUSC(IZQUIERDA(A2,2))");
    Formato f;
    f.negrita = true;
    f.fondo = 0xffff00;
    l.ponerFormato(0, 0, 0, f);
    l.poner(0, 8, 0, "Resumen del mes");
    l.combinar(0, 8, 0, 9, 2);   // A9:C10
    l.ponerFilaFija(0, true);
    int h = l.agregarHoja("Mis datos");
    l.poner(h, 0, 0, "=Hoja1!B4*2");
    l.poner(h, 1, 0, "=SI(A1>10,\"alto\",\"bajo\")");
}

Presentacion presentacion() {
    Presentacion p;
    p.diapositivas[0].cajas[0].texto = "Título de la charla";
    p.diapositivas[0].fondo = 0x1f4e79;
    p.diapositivas[0].cajas[0].color = 0xffffff;
    p.diapositivas[0].notas = "Saludar al público";
    Diapositiva d = Presentacion::dePlantilla(Presentacion::TITULO_Y_VINETAS);
    d.cajas[0].texto = "Puntos";
    d.cajas[1].texto = "uno\ndos\ntres";
    d.cajas[1].estilos = "AAAABBBACCCC";   // "dos" en negrita, "tres" en cursiva
    p.diapositivas.push_back(d);
    return p;
}

bool cerca(double a, double b) { return std::fabs(a - b) < 1e-6; }

void comprobarTexto(const std::string& ruta, bool odt) {
    std::printf("%s\n", ruta.c_str());
    DocTexto d;
    std::string err;
    bool ok = odt ? formatos::abrirOdt(ruta, d, err) : formatos::abrirDocx(ruta, d, err);
    revisar(ok, "se abre " + err);
    if (!ok) return;
    DocTexto o = texto();
    std::string a = d.texto, b = o.texto;
    while (!a.empty() && a.back() == '\n') a.pop_back();
    revisar(a == b, "mismo texto");
    if (a != b) std::printf("    esperado: [%s]\n    leído:    [%s]\n", b.c_str(), a.c_str());
    auto ps = d.parrafos();
    revisar(!ps.empty() && ps[0].tipo == TITULO1, "el primer párrafo es título 1");
    revisar(ps.size() > 2 && ps[2].tipo == TITULO2, "el tercero es título 2");
    revisar(ps.size() > 4 && ps[3].lista && ps[4].lista, "la lista sigue siendo lista");
}

void comprobarLibro(const std::string& ruta, bool ods) {
    std::printf("%s\n", ruta.c_str());
    Libro l;
    std::string err, aviso;
    bool ok = ods ? formatos::abrirOds(ruta, l, err, aviso) : formatos::abrirXlsx(ruta, l, err, aviso);
    revisar(ok, "se abre " + err);
    if (!ok) return;
    if (!aviso.empty()) std::printf("    aviso: %s\n", aviso.c_str());
    revisar(l.hojas() == 2 && l.nombreHoja(1) == "Mis datos", "dos hojas, la segunda \"Mis datos\"");
    revisar(cerca(l.valor(0, 3, 1).num, 32.5), "SUMA = 32.5 (fórmula: " + l.crudo(0, 3, 1) + ")");
    revisar(cerca(l.valor(0, 4, 1).num, 20), "BUSCARV = 20 (fórmula: " + l.crudo(0, 4, 1) + ")");
    revisar(cerca(l.valor(0, 5, 1).num, 16.3), "REDONDEAR(PROMEDIO) = 16.3");
    revisar(l.mostrar(0, 6, 0) == "PA", "MAYUSC(IZQUIERDA) = PA");
    if (l.hojas() == 2) {
        revisar(cerca(l.valor(1, 0, 0).num, 65), "otra hoja: Hoja1!B4*2 = 65 (fórmula: " + l.crudo(1, 0, 0) + ")");
        revisar(l.mostrar(1, 1, 0) == "alto", "SI = alto");
    }
    revisar(l.formato(0, 0, 0).negrita, "A1 sigue en negrita");
    revisar(l.formato(0, 0, 0).fondo == 0xffff00, "A1 sigue con fondo amarillo");
    const Libro::Combinada* m = l.combinadaEn(0, 9, 2);
    revisar(m && m->f1 == 8 && m->c1 == 0 && m->f2 == 9 && m->c2 == 2 && l.combinadas(0).size() == 1,
            "A9:C10 sigue combinada");
    revisar(l.crudo(0, 8, 0) == "Resumen del mes", "con su texto");
    // LibreOffice sin pantalla (--convert-to) no tiene vista y descarta los ajustes de
    // vista (settings.xml "Views", el pane de XLSX): la fila fija no se puede validar asi.
    std::printf("  nota  primera fila fija: %s (sin pantalla LibreOffice no la conserva)\n",
                l.filaFija(0) ? "se conservó" : "no llegó");
}

void comprobarPresentacion(const std::string& ruta, bool odp) {
    std::printf("%s\n", ruta.c_str());
    Presentacion p;
    std::string err, aviso;
    bool ok = odp ? formatos::abrirOdp(ruta, p, err) : formatos::abrirPptx(ruta, p, err, aviso);
    revisar(ok, "se abre " + err);
    if (!ok) return;
    revisar(p.diapositivas.size() == 2, "dos diapositivas");
    if (p.diapositivas.size() != 2) return;
    const Diapositiva& a = p.diapositivas[0];
    bool titulo = false, blanco = false;
    for (const Caja& c : a.cajas)
        if (c.texto == "Título de la charla") { titulo = true; blanco = c.color == 0xffffff; }
    revisar(titulo, "el título está");
    revisar(blanco, "el título sigue blanco");
    revisar(a.fondo == 0x1f4e79, "el fondo sigue azul");
    revisar(a.notas == "Saludar al público", "las notas del orador están (\"" + a.notas + "\")");
    bool vinetas = false, tramos = false;
    for (const Caja& c : p.diapositivas[1].cajas)
        if (c.texto == "uno\ndos\ntres") {
            vinetas = c.vinetas;
            tramos = !c.negrita && c.bits(0) == 0 && c.bits(4) == Caja::NEGRITA && c.bits(8) == Caja::CURSIVA;
        }
    revisar(vinetas, "la lista con viñetas de la segunda está");
    revisar(tramos, "\"dos\" sigue en negrita y \"tres\" en cursiva");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "uso: muestras generar|comprobar DIR\n");
        return 2;
    }
    std::string dir = argv[2], err;
    if (std::strcmp(argv[1], "generar") == 0) {
        Libro l;
        libro(l);
        bool ok = formatos::guardarOdt(texto(), dir + "/muestra.odt", err) &&
                  formatos::guardarOds(l, dir + "/muestra.ods", err) &&
                  formatos::guardarOdp(presentacion(), dir + "/muestra.odp", err);
        if (!ok) std::fprintf(stderr, "%s\n", err.c_str());
        return ok ? 0 : 1;
    }
    comprobarTexto(dir + "/odf/muestra.odt", true);
    comprobarTexto(dir + "/ooxml/muestra.docx", false);
    comprobarLibro(dir + "/odf/muestra.ods", true);
    comprobarLibro(dir + "/ooxml/muestra.xlsx", false);
    comprobarPresentacion(dir + "/odf/muestra.odp", true);
    comprobarPresentacion(dir + "/ooxml/muestra.pptx", false);
    std::printf("%d fallos\n", fallos);
    return fallos ? 1 : 0;
}
