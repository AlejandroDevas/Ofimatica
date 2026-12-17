#include "grafico_datos.h"
#include <algorithm>
#include <cmath>

DatosGrafico DatosGrafico::deRango(Libro& libro, int h, int f1, int c1, int f2, int c2) {
    DatosGrafico d;
    int uf, uc;
    libro.areaUsada(h, uf, uc);
    f2 = std::min(f2, uf);
    c2 = std::min(c2, uc);
    if (f2 < f1 || c2 < c1) { d.error = "El rango elegido está vacío."; return d; }
    auto esTexto = [&](int f, int c) { return libro.valor(h, f, c).tipo == Valor::TEXTO; };

    bool encabezado = false;   // primera fila con nombres
    for (int c = c1; c <= c2; c++) if (esTexto(f1, c) && f2 > f1) encabezado = true;
    int primeraFila = encabezado ? f1 + 1 : f1;
    bool etiquetas = false;    // primera columna con etiquetas
    for (int f = primeraFila; f <= f2; f++) if (esTexto(f, c1)) etiquetas = true;
    if (c1 == c2) etiquetas = false;
    int primeraCol = etiquetas ? c1 + 1 : c1;
    if (f2 - primeraFila + 1 > MAX_PUNTOS) { d.error = "Son demasiados datos para un gráfico (más de 2000 filas)."; return d; }

    for (int f = primeraFila; f <= f2; f++)
        d.etiquetas.push_back(etiquetas ? libro.mostrar(h, f, c1) : std::to_string(f - primeraFila + 1));
    for (int c = primeraCol; c <= c2; c++) {
        Serie s;
        s.nombre = encabezado ? libro.mostrar(h, f1, c) : "Serie " + Formula::nombreColumna(c);
        bool hayNumeros = false;
        for (int f = primeraFila; f <= f2; f++) {
            Valor v = libro.valor(h, f, c);
            if (v.tipo == Valor::NUMERO) { s.valores.push_back(v.num); hayNumeros = true; }
            else s.valores.push_back(0);
        }
        if (hayNumeros) d.series.push_back(s);
    }
    if (d.series.empty()) d.error = "El rango no tiene números para graficar.";
    return d;
}

void escalaEje(double minimo, double maximo, double& desde, double& hasta, double& paso) {
    minimo = std::min(0.0, minimo);
    maximo = std::max(0.0, maximo);
    if (maximo - minimo < 1e-12) maximo = minimo + 1;
    double bruto = (maximo - minimo) / 5;
    double mag = std::pow(10.0, std::floor(std::log10(bruto)));
    double n = bruto / mag;
    paso = (n <= 1 ? 1 : n <= 2 ? 2 : n <= 2.5 ? 2.5 : n <= 5 ? 5 : 10) * mag;
    desde = std::floor(minimo / paso) * paso;
    hasta = std::ceil(maximo / paso) * paso;
}
