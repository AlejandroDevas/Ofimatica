#include "utf8.h"
#include "libro.h"
#include "plataforma.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <unordered_set>
#include <utility>
#include <functional>

namespace {

const std::string VACIA;
const Formato FORMATO_NORMAL;

std::string mayusculas(const std::string& s) { return utf8::mayusculas(s); }

std::string recortar(const std::string& s) {
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

}  // namespace

Libro::Libro() { vaciar(); }

// ---- hojas -------------------------------------------------------------------------

std::string Libro::nombreLibre() const {
    for (int i = 1;; i++) {
        std::string n = "Hoja" + std::to_string(i);
        if (buscarHoja(n) < 0) return n;
    }
}

int Libro::agregarHoja(const std::string& nombre) {
    Hoja h;
    h.nombre = (nombre.empty() || buscarHoja(nombre) >= 0) ? nombreLibre() : nombre;
    hojas_.push_back(std::move(h));
    reconstruirDependencias();   // una formula podia apuntar a una hoja que no existia
    return hojas() - 1;
}

bool Libro::renombrarHoja(int h, const std::string& nombre) {
    std::string n = recortar(nombre);
    if (n.empty() || n.find_first_of("[]*?:/\\'!") != std::string::npos) return false;
    int otra = buscarHoja(n);
    if (otra >= 0 && otra != h) return false;
    // Las formulas que nombraban la hoja vieja pasan a nombrar la nueva.
    std::string viejo = hojas_[h].nombre;
    hojas_[h].nombre = n;
    for (Hoja& hj : hojas_) {
        for (auto& kv : hj.celdas) {
            Celda& c = kv.second;
            if (!c.formula || !c.formula->valida()) continue;
            bool usa = false;
            for (const Formula::Rango& r : c.formula->referencias())
                if (!r.hoja.empty() && mayusculas(r.hoja) == mayusculas(viejo)) usa = true;
            if (!usa) continue;
            // reescribir desde el arbol: el texto de la formula puede tener el mismo
            // nombre dentro de un texto entre comillas o de otro nombre de hoja
            std::string t = "=" + c.formula->conHojaRenombrada(viejo, n, regional);
            c.crudo = t;
            c.formula.reset(new Formula(Formula::compilar(t.substr(1), regional)));
        }
    }
    reconstruirDependencias();
    return true;
}

bool Libro::eliminarHoja(int h) {
    if (hojas() <= 1 || h < 0 || h >= hojas()) return false;
    hojas_.erase(hojas_.begin() + h);
    reconstruirDependencias();
    return true;
}

int Libro::buscarHoja(const std::string& nombre) const {
    std::string n = mayusculas(nombre);
    for (int i = 0; i < hojas(); i++) if (mayusculas(hojas_[i].nombre) == n) return i;
    return -1;
}

void Libro::vaciar() {
    hojas_.clear();
    limpiarDependencias();
    Hoja h;
    h.nombre = "Hoja1";
    hojas_.push_back(std::move(h));
}

// ---- celdas combinadas ---------------------------------------------------------------

const Libro::Combinada* Libro::combinadaEn(int h, int f, int c) const {
    if (h < 0 || h >= hojas()) return nullptr;
    for (const Combinada& m : hojas_[h].combinadas) if (m.contiene(f, c)) return &m;
    return nullptr;
}

void Libro::ampliar(int h, int& f1, int& c1, int& f2, int& c2) const {
    if (h < 0 || h >= hojas()) return;
    for (bool cambio = true; cambio;) {   // agrandar puede alcanzar otra combinada
        cambio = false;
        for (const Combinada& m : hojas_[h].combinadas) {
            if (!m.toca(f1, c1, f2, c2)) continue;
            if (m.f1 < f1) { f1 = m.f1; cambio = true; }
            if (m.c1 < c1) { c1 = m.c1; cambio = true; }
            if (m.f2 > f2) { f2 = m.f2; cambio = true; }
            if (m.c2 > c2) { c2 = m.c2; cambio = true; }
        }
    }
}

int Libro::descombinar(int h, int f1, int c1, int f2, int c2) {
    if (h < 0 || h >= hojas()) return 0;
    auto& v = hojas_[h].combinadas;
    size_t antes = v.size();
    v.erase(std::remove_if(v.begin(), v.end(), [&](const Combinada& m) { return m.toca(f1, c1, f2, c2); }), v.end());
    return static_cast<int>(antes - v.size());
}

bool Libro::combinar(int h, int f1, int c1, int f2, int c2) {
    if (h < 0 || h >= hojas()) return false;
    f1 = std::max(f1, 0); c1 = std::max(c1, 0);
    f2 = std::min(f2, FILAS - 1); c2 = std::min(c2, COLUMNAS - 1);
    if (f2 < f1 || c2 < c1 || (f1 == f2 && c1 == c2)) return false;
    descombinar(h, f1, c1, f2, c2);
    std::vector<std::pair<int, int>> vaciar;
    for (const auto& kv : hojas_[h].celdas) {
        int f = static_cast<int>(kv.first >> 10), c = static_cast<int>(kv.first & 0x3ff);
        if (f >= f1 && f <= f2 && c >= c1 && c <= c2 && !(f == f1 && c == c1) && !kv.second.crudo.empty())
            vaciar.push_back({f, c});
    }
    for (auto& p : vaciar) poner(h, p.first, p.second, "");
    hojas_[h].combinadas.push_back({f1, c1, f2, c2});
    return true;
}

// ---- celdas --------------------------------------------------------------------------

Libro::Celda* Libro::buscar(int h, int f, int c) {
    if (h < 0 || h >= hojas() || !dentro(f, c)) return nullptr;
    auto it = hojas_[h].celdas.find(clave(f, c));
    return it == hojas_[h].celdas.end() ? nullptr : &it->second;
}

const Libro::Celda* Libro::buscar(int h, int f, int c) const {
    return const_cast<Libro*>(this)->buscar(h, f, c);
}

const std::string& Libro::crudo(int h, int f, int c) const {
    const Celda* x = buscar(h, f, c);
    return x ? x->crudo : VACIA;
}

bool Libro::esFormula(int h, int f, int c) const {
    const Celda* x = buscar(h, f, c);
    return x && x->formula;
}

std::string Libro::errorDeFormula(int h, int f, int c) const {
    const Celda* x = buscar(h, f, c);
    return (x && x->formula) ? x->formula->error() : "";
}

void Libro::poner(int h, int f, int c, const std::string& texto) {
    if (h < 0 || h >= hojas() || !dentro(f, c)) return;
    Hoja& hoja = hojas_[h];
    uint32_t k = clave(f, c);
    auto it = hoja.celdas.find(k);
    if (it != hoja.celdas.end()) {
        if (it->second.crudo == texto) return;
        if (it->second.formula) desregistrar(h, f, c, *it->second.formula);
    }
    if (texto.empty()) {
        if (it != hoja.celdas.end()) {
            if (it->second.fmt == FORMATO_NORMAL) hoja.celdas.erase(it);
            else { it->second.crudo.clear(); it->second.formula.reset(); it->second.valor = Valor(); it->second.estado = LIMPIA; }
        }
        invalidar(h, f, c);
        return;
    }
    Celda& x = hoja.celdas[k];
    x.crudo = texto;
    x.formula.reset();
    x.valor = Valor();
    if (texto.size() > 1 && texto[0] == '=') {
        x.formula.reset(new Formula(Formula::compilar(texto.substr(1), regional)));
        x.estado = SUCIA;
        registrar(h, f, c, *x.formula);
    } else {
        x.estado = LIMPIA;
        double d;
        if (texto[0] == '\'') x.valor = Valor::texto(texto.substr(1));   // '123 se queda como texto
        else if (x.fmt.tipo != Formato::TEXTO && esNumero(texto, d)) {
            x.valor = Valor::numero(d);
            // "50%" y "$1200" ponen el formato solo (si la celda no tenia uno)
            std::string t = recortar(texto);
            if (x.fmt.tipo == Formato::GENERAL && !t.empty()) {
                if (t.back() == '%') { x.fmt.tipo = Formato::PORCENTAJE; x.fmt.decimales = 0; }
                else if (t[0] == '$') { x.fmt.tipo = Formato::MONEDA; x.fmt.decimales = 2; }
            }
        } else x.valor = Valor::texto(texto);
    }
    invalidar(h, f, c);
}

Valor Libro::valor(int h, int f, int c) {
    Celda* x = buscar(h, f, c);
    if (!x) return Valor();
    if (x->formula && x->estado != LIMPIA) asegurar(h, f, c);
    return x->valor;
}

const Formato& Libro::formato(int h, int f, int c) const {
    const Celda* x = buscar(h, f, c);
    return x ? x->fmt : FORMATO_NORMAL;
}

void Libro::ponerFormato(int h, int f, int c, const Formato& fmt) {
    if (h < 0 || h >= hojas() || !dentro(f, c)) return;
    Hoja& hoja = hojas_[h];
    auto it = hoja.celdas.find(clave(f, c));
    if (it == hoja.celdas.end()) {
        if (fmt == FORMATO_NORMAL) return;
        hoja.celdas[clave(f, c)].fmt = fmt;
        return;
    }
    bool eraTexto = it->second.fmt.tipo == Formato::TEXTO;
    it->second.fmt = fmt;
    if (it->second.crudo.empty() && fmt == FORMATO_NORMAL) { hoja.celdas.erase(it); return; }
    // pasar a "texto" (o dejar de serlo) cambia como se interpreta lo escrito
    if (eraTexto != (fmt.tipo == Formato::TEXTO) && !it->second.formula) {
        std::string t = it->second.crudo;
        it->second.crudo.clear();
        poner(h, f, c, t);
    }
}

int Libro::anchoColumna(int h, int c) const {
    auto it = hojas_[h].anchos.find(c);
    return it == hojas_[h].anchos.end() ? ANCHO_COLUMNA : it->second;
}

void Libro::ponerAnchoColumna(int h, int c, int ancho) {
    if (ancho <= 0 || ancho == ANCHO_COLUMNA) hojas_[h].anchos.erase(c);
    else hojas_[h].anchos[c] = ancho;
}

void Libro::areaUsada(int h, int& ultimaFila, int& ultimaCol) const {
    ultimaFila = ultimaCol = -1;
    for (const auto& kv : hojas_[h].celdas) {
        if (kv.second.crudo.empty()) continue;
        ultimaFila = std::max(ultimaFila, static_cast<int>(kv.first >> 10));
        ultimaCol = std::max(ultimaCol, static_cast<int>(kv.first & 0x3ff));
    }
}

void Libro::recorrer(int h, const std::function<void(int, int, const std::string&, const Formato&)>& fn) const {
    std::vector<uint32_t> claves;
    claves.reserve(hojas_[h].celdas.size());
    for (const auto& kv : hojas_[h].celdas) claves.push_back(kv.first);
    std::sort(claves.begin(), claves.end());   // la clave ya ordena por fila y luego columna
    for (uint32_t k : claves) {
        const Celda& x = hojas_[h].celdas.at(k);
        fn(static_cast<int>(k >> 10), static_cast<int>(k & 0x3ff), x.crudo, x.fmt);
    }
}

// ---- grafo de dependencias ------------------------------------------------------------

void Libro::registrar(int h, int f, int c, const Formula& fx) {
    uint64_t yo = claveG(h, f, c);
    for (const Formula::Rango& r : fx.referencias()) {
        int hh = r.hoja.empty() ? h : buscarHoja(r.hoja);
        if (hh < 0) continue;
        if (r.f1 == r.f2 && r.c1 == r.c2) dependientes_[claveG(hh, r.f1, r.c1)].push_back(yo);
        else {
            DepRango d{hh, std::min(r.f1, r.f2), std::min(r.c1, r.c2), std::max(r.f1, r.f2), std::max(r.c1, r.c2), yo};
            int b1 = d.f1 / FILAS_BLOQUE, b2 = d.f2 / FILAS_BLOQUE;
            if (b2 - b1 + 1 > MAX_BLOQUES) depGrandes_.push_back(d);
            else for (int b = b1; b <= b2; b++) depBloques_[claveBloque(hh, b)].push_back(d);
            rangosDe_[yo].push_back(d);
        }
    }
}

void Libro::desregistrar(int h, int f, int c, const Formula& fx) {
    uint64_t yo = claveG(h, f, c);
    for (const Formula::Rango& r : fx.referencias()) {
        int hh = r.hoja.empty() ? h : buscarHoja(r.hoja);
        if (hh < 0 || r.f1 != r.f2 || r.c1 != r.c2) continue;
        auto it = dependientes_.find(claveG(hh, r.f1, r.c1));
        if (it == dependientes_.end()) continue;
        auto& v = it->second;
        auto p = std::find(v.begin(), v.end(), yo);
        if (p != v.end()) v.erase(p);
        if (v.empty()) dependientes_.erase(it);
    }
    auto rd = rangosDe_.find(yo);
    if (rd == rangosDe_.end()) return;
    auto deEsta = [yo](const DepRango& d) { return d.formula == yo; };
    for (const DepRango& d : rd->second) {
        int b1 = d.f1 / FILAS_BLOQUE, b2 = d.f2 / FILAS_BLOQUE;
        if (b2 - b1 + 1 > MAX_BLOQUES) {
            depGrandes_.erase(std::remove_if(depGrandes_.begin(), depGrandes_.end(), deEsta), depGrandes_.end());
            continue;
        }
        for (int b = b1; b <= b2; b++) {
            auto it = depBloques_.find(claveBloque(d.h, b));
            if (it == depBloques_.end()) continue;
            auto& v = it->second;
            v.erase(std::remove_if(v.begin(), v.end(), deEsta), v.end());
            if (v.empty()) depBloques_.erase(it);
        }
    }
    rangosDe_.erase(rd);
}

void Libro::reconstruirDependencias() {
    limpiarDependencias();
    for (int h = 0; h < hojas(); h++)
        for (auto& kv : hojas_[h].celdas) {
            if (!kv.second.formula) continue;
            registrar(h, static_cast<int>(kv.first >> 10), static_cast<int>(kv.first & 0x3ff), *kv.second.formula);
            kv.second.estado = SUCIA;
        }
}

// Si una celda esta sucia, todos los que dependen de ella tambien lo estan (se
// marcan juntos), asi que el recorrido no necesita pasar dos veces por la misma.
void Libro::invalidar(int h, int f, int c) {
    std::deque<uint64_t> cola;
    cola.push_back(claveG(h, f, c));
    while (!cola.empty()) {
        uint64_t k = cola.front();
        cola.pop_front();
        int kh, kf, kc;
        separar(k, kh, kf, kc);
        auto marcar = [&](uint64_t d) {
            int dh, df, dc;
            separar(d, dh, df, dc);
            Celda* x = buscar(dh, df, dc);
            if (!x || !x->formula || x->estado == SUCIA) return;
            x->estado = SUCIA;
            cola.push_back(d);
        };
        auto it = dependientes_.find(k);
        if (it != dependientes_.end()) for (uint64_t d : it->second) marcar(d);
        auto dentro = [&](const DepRango& r) { return r.h == kh && kf >= r.f1 && kf <= r.f2 && kc >= r.c1 && kc <= r.c2; };
        auto bl = depBloques_.find(claveBloque(kh, kf / FILAS_BLOQUE));
        if (bl != depBloques_.end())
            for (size_t i = 0; i < bl->second.size(); i++)   // por indice: marcar() no toca el indice
                if (dentro(bl->second[i])) marcar(bl->second[i].formula);
        for (const DepRango& r : depGrandes_) if (dentro(r)) marcar(r.formula);
    }
}

// Recorre las celdas existentes de un rango: por coordenadas si el rango es chico,
// o por las celdas de la hoja si el rango es enorme (A1:A65536 en una hoja casi vacia).
void Libro::recorrerCeldas(int h, int f1, int c1, int f2, int c2, const std::function<void(int, int, Celda&)>& fn) {
    if (h < 0 || h >= hojas()) return;
    f1 = std::max(f1, 0); c1 = std::max(c1, 0);
    f2 = std::min(f2, FILAS - 1); c2 = std::min(c2, COLUMNAS - 1);
    if (f1 > f2 || c1 > c2) return;
    auto& celdas = hojas_[h].celdas;
    double area = static_cast<double>(f2 - f1 + 1) * (c2 - c1 + 1);
    if (area <= 4.0 * celdas.size() + 64) {
        for (int f = f1; f <= f2; f++)
            for (int c = c1; c <= c2; c++) {
                auto it = celdas.find(clave(f, c));
                if (it != celdas.end()) fn(f, c, it->second);
            }
        return;
    }
    std::vector<uint32_t> claves;
    for (auto& kv : celdas) {
        int f = static_cast<int>(kv.first >> 10), c = static_cast<int>(kv.first & 0x3ff);
        if (f >= f1 && f <= f2 && c >= c1 && c <= c2) claves.push_back(kv.first);
    }
    std::sort(claves.begin(), claves.end());
    for (uint32_t k : claves) fn(static_cast<int>(k >> 10), static_cast<int>(k & 0x3ff), celdas.at(k));
}

void Libro::precedentes(int h, int f, int c, std::vector<uint64_t>& out) {
    out.clear();
    Celda* x = buscar(h, f, c);
    if (!x || !x->formula) return;
    for (const Formula::Rango& r : x->formula->referencias()) {
        int hh = r.hoja.empty() ? h : buscarHoja(r.hoja);
        recorrerCeldas(hh, r.f1, r.c1, r.f2, r.c2, [&](int pf, int pc, Celda& p) {
            if (p.formula && p.estado != LIMPIA) out.push_back(claveG(hh, pf, pc));
        });
    }
}

// Calcula la celda en orden: primero lo que necesita (recorrido en profundidad con
// pila propia, sin recursion). Las celdas del camino actual estan VISITANDO: si
// una celda necesita a otra del camino, hay un ciclo.
void Libro::asegurar(int h, int f, int c) {
    struct Paso { uint64_t k; bool expandido; };
    std::vector<Paso> pila;
    std::unordered_set<uint64_t> enCiclo;
    std::vector<uint64_t> precs;
    Celda* raiz = buscar(h, f, c);
    if (!raiz || !raiz->formula || raiz->estado == LIMPIA) return;
    pila.push_back({claveG(h, f, c), false});
    while (!pila.empty()) {
        Paso p = pila.back();
        int ph, pf, pc;
        separar(p.k, ph, pf, pc);
        Celda* x = buscar(ph, pf, pc);
        if (!p.expandido) {
            if (x->estado != SUCIA) { pila.pop_back(); continue; }   // ya calculada por otro camino
            pila.back().expandido = true;
            x->estado = VISITANDO;
            precedentes(ph, pf, pc, precs);
            for (uint64_t q : precs) {
                int qh, qf, qc;
                separar(q, qh, qf, qc);
                Celda* y = buscar(qh, qf, qc);
                if (y->estado == VISITANDO) enCiclo.insert(p.k);
                else if (y->estado == SUCIA) pila.push_back({q, false});
            }
            continue;
        }
        if (enCiclo.count(p.k) || !x->formula->valida()) x->valor = Valor::error(enCiclo.count(p.k) ? "#CICLO!" : "#ERROR!");
        else x->valor = x->formula->evaluar(*this, ph);
        x->estado = LIMPIA;
        pila.pop_back();
    }
}

// ---- ContextoFormula --------------------------------------------------------------------

int Libro::indiceHoja(const std::string& nombre, int) const { return buscarHoja(nombre); }

Valor Libro::valorCelda(int h, int f, int c) {
    Celda* x = buscar(h, f, c);
    if (!x) return Valor();
    if (x->formula) {
        if (x->estado == VISITANDO) return Valor::error("#CICLO!");
        if (x->estado == SUCIA) asegurar(h, f, c);   // no deberia pasar: asegurar ya calculo los precedentes
    }
    return x->valor;
}

void Libro::recorrerRango(int h, int f1, int c1, int f2, int c2, const std::function<void(const Valor&)>& fn) {
    recorrerCeldas(h, f1, c1, f2, c2, [&](int f, int c, Celda& x) {
        if (x.crudo.empty()) return;
        fn(valorCelda(h, f, c));
    });
}

// ---- edicion por bloques -------------------------------------------------------------------

std::vector<Libro::CeldaGuardada> Libro::copiarRango(int h, int f1, int c1, int f2, int c2) const {
    std::vector<CeldaGuardada> v;
    const_cast<Libro*>(this)->recorrerCeldas(h, f1, c1, f2, c2, [&](int f, int c, Celda& x) {
        v.push_back({f, c, x.crudo, x.fmt});
    });
    return v;
}

void Libro::restaurarRango(int h, int f1, int c1, int f2, int c2, const std::vector<CeldaGuardada>& celdas) {
    std::vector<std::pair<int, int>> borrar;
    recorrerCeldas(h, f1, c1, f2, c2, [&](int f, int c, Celda&) { borrar.emplace_back(f, c); });
    for (auto& fc : borrar) { poner(h, fc.first, fc.second, ""); ponerFormato(h, fc.first, fc.second, Formato()); }
    for (const CeldaGuardada& g : celdas) {
        ponerFormato(h, g.f, g.c, g.fmt);
        poner(h, g.f, g.c, g.crudo);
    }
}

void Libro::ordenar(int h, int f1, int c1, int f2, int c2, int colClave, bool ascendente) {
    if (f1 >= f2) return;
    // orden en español (á = a, ñ despues de n), con la clave calculada una vez por fila
    struct Fila { std::vector<CeldaGuardada> celdas; Valor clave; std::string orden, mayus; int original; };
    std::vector<Fila> filas(f2 - f1 + 1);
    for (int f = f1; f <= f2; f++) {
        Fila& fi = filas[f - f1];
        fi.clave = valor(h, f, colClave);
        fi.original = f;
        if (fi.clave.tipo == Valor::TEXTO) { fi.orden = utf8::claveOrden(fi.clave.txt); fi.mayus = utf8::mayusculas(fi.clave.txt); }
    }
    for (const CeldaGuardada& g : copiarRango(h, f1, c1, f2, c2)) filas[g.f - f1].celdas.push_back(g);
    // Vacias siempre al final; numeros antes que texto.
    auto orden = [&](const Fila& a, const Fila& b) {
        bool va = a.clave.tipo == Valor::VACIO, vb = b.clave.tipo == Valor::VACIO;
        if (va || vb) return !va && vb;
        int ra = a.clave.tipo == Valor::TEXTO ? 1 : 0, rb = b.clave.tipo == Valor::TEXTO ? 1 : 0;
        int r;
        if (ra != rb) r = ra < rb ? -1 : 1;
        else if (ra) { r = a.orden.compare(b.orden); if (r == 0) r = a.mayus.compare(b.mayus); }
        else r = a.clave.num < b.clave.num ? -1 : (a.clave.num > b.clave.num ? 1 : 0);
        return ascendente ? r < 0 : r > 0;
    };
    std::stable_sort(filas.begin(), filas.end(), orden);
    std::vector<CeldaGuardada> nuevas;
    for (int i = 0; i < static_cast<int>(filas.size()); i++)
        for (CeldaGuardada g : filas[i].celdas) {
            int df = (f1 + i) - g.f;
            g.f = f1 + i;
            if (!g.crudo.empty() && g.crudo[0] == '=') g.crudo = desplazar(g.crudo, df, 0);
            nuevas.push_back(g);
        }
    restaurarRango(h, f1, c1, f2, c2, nuevas);
}

void Libro::rellenar(int h, int f1, int c1, int f2, int c2, int hastaF, int hastaC) {
    bool vertical = hastaF < f1 || hastaF > f2;
    if (!vertical && hastaC >= c1 && hastaC <= c2) return;
    int largo = vertical ? f2 - f1 + 1 : c2 - c1 + 1;   // celdas de origen en la direccion de relleno
    int ancho = vertical ? c2 - c1 + 1 : f2 - f1 + 1;
    bool haciaAtras = vertical ? hastaF < f1 : hastaC < c1;
    int destino = vertical ? (haciaAtras ? f1 - hastaF : hastaF - f2) : (haciaAtras ? c1 - hastaC : hastaC - c2);
    for (int k = 0; k < ancho; k++) {
        auto celda = [&](int i, int& f, int& c) {   // i: posicion a lo largo (0 = primera del origen)
            f = vertical ? f1 + i : f1 + k;
            c = vertical ? c1 + k : c1 + i;
        };
        // serie numerica: todas las celdas de origen son numeros escritos (no formulas)
        std::vector<double> nums;
        for (int i = 0; i < largo; i++) {
            int f, c;
            celda(i, f, c);
            double d;
            if (esFormula(h, f, c) || !esNumero(crudo(h, f, c), d)) { nums.clear(); break; }
            nums.push_back(d);
        }
        double paso = 0;
        if (nums.size() >= 2) {
            // regresion lineal simple: con 1,2,3 da paso 1; con 2,4 da 2
            double n = static_cast<double>(nums.size()), sx = 0, sy = 0, sxy = 0, sxx = 0;
            for (size_t i = 0; i < nums.size(); i++) { sx += i; sy += nums[i]; sxy += i * nums[i]; sxx += double(i) * i; }
            paso = (n * sxy - sx * sy) / (n * sxx - sx * sx);
        }
        for (int j = 1; j <= destino; j++) {
            int i = haciaAtras ? -j : largo - 1 + j;                 // posicion destino
            int origen = ((i % largo) + largo) % largo;              // celda que se repite
            int fo, co, fd, cd;
            celda(origen, fo, co);
            celda(i, fd, cd);
            if (!dentro(fd, cd)) continue;
            ponerFormato(h, fd, cd, formato(h, fo, co));
            if (nums.size() >= 2) {
                double v = haciaAtras ? nums.front() - paso * j : nums.back() + paso * j;
                char buf[40];
                std::snprintf(buf, sizeof buf, "%.15g", v);
                std::string t = buf;
                if (regional.comaDecimal) std::replace(t.begin(), t.end(), '.', ',');
                poner(h, fd, cd, t);
            } else {
                poner(h, fd, cd, desplazar(crudo(h, fo, co), fd - fo, cd - co));
            }
        }
    }
}

std::string Libro::aTsv(int h, int f1, int c1, int f2, int c2) {
    int uf, uc;
    areaUsada(h, uf, uc);
    f2 = std::min(f2, uf);
    c2 = std::min(c2, uc);
    std::string out;
    for (int f = f1; f <= f2; f++) {
        for (int c = c1; c <= c2; c++) {
            if (c > c1) out += '\t';
            std::string t = mostrar(h, f, c);
            if (t.find_first_of("\t\n\"") != std::string::npos) {
                std::string q = "\"";
                for (char ch : t) { if (ch == '"') q += '"'; q += ch; }
                t = q + "\"";
            }
            out += t;
        }
        out += '\n';
    }
    return out;
}

std::vector<std::vector<std::string>> Libro::leerTsv(const std::string& texto) {
    std::vector<std::vector<std::string>> filas(1);
    std::string campo;
    bool comillas = false;
    for (size_t i = 0; i < texto.size(); i++) {
        char ch = texto[i];
        if (comillas) {
            if (ch == '"') {
                if (i + 1 < texto.size() && texto[i + 1] == '"') { campo += '"'; i++; }
                else comillas = false;
            } else campo += ch;
        } else if (ch == '"' && campo.empty()) comillas = true;
        else if (ch == '\t') { filas.back().push_back(campo); campo.clear(); }
        else if (ch == '\r') {}
        else if (ch == '\n') { filas.back().push_back(campo); campo.clear(); filas.emplace_back(); }
        else campo += ch;
    }
    if (!campo.empty() || !filas.back().empty()) filas.back().push_back(campo);
    if (filas.back().empty()) filas.pop_back();
    return filas;
}

Libro::Instantanea Libro::instantanea() const {
    Instantanea r;
    for (int h = 0; h < hojas(); h++) {
        Instantanea::HojaGuardada g;
        g.nombre = hojas_[h].nombre;
        g.anchos = hojas_[h].anchos;
        g.combinadas = hojas_[h].combinadas;
        g.filaFija = hojas_[h].filaFija;
        recorrer(h, [&](int f, int c, const std::string& crudo, const Formato& fmt) { g.celdas.push_back({f, c, crudo, fmt}); });
        r.hojas.push_back(std::move(g));
    }
    return r;
}

void Libro::restaurar(const Instantanea& ins) {
    hojas_.clear();
    limpiarDependencias();
    for (const auto& g : ins.hojas) {
        Hoja h;
        h.nombre = g.nombre;
        h.anchos = g.anchos;
        h.combinadas = g.combinadas;
        h.filaFija = g.filaFija;
        hojas_.push_back(std::move(h));
    }
    if (hojas_.empty()) { vaciar(); return; }
    // primero todas las hojas existen, despues las celdas (las formulas nombran otras hojas)
    for (int h = 0; h < hojas(); h++)
        for (const CeldaGuardada& c : ins.hojas[h].celdas) {
            ponerFormato(h, c.f, c.c, c.fmt);
            poner(h, c.f, c.c, c.crudo);
        }
}

int Libro::estructura(int h, bool filas, int desde, int n) {
    if (h < 0 || h >= hojas() || n == 0 || desde < 0) return 0;
    const std::string nombre = hojas_[h].nombre;
    int limite = filas ? FILAS : COLUMNAS;
    int perdidas = 0;
    Instantanea ins = instantanea();
    for (int s = 0; s < hojas(); s++) {
        auto& celdas = ins.hojas[s].celdas;
        std::vector<CeldaGuardada> nuevas;
        nuevas.reserve(celdas.size());
        for (CeldaGuardada c : celdas) {
            // la formula: compilada otra vez (la de la celda puede no existir si es texto)
            if (c.crudo.size() > 1 && c.crudo[0] == '=') {
                Formula fx = Formula::compilar(c.crudo.substr(1), regional);
                if (fx.valida()) c.crudo = "=" + fx.conEstructura(filas, desde, n, nombre, s == h, regional);
            }
            if (s == h) {
                int& x = filas ? c.f : c.c;
                if (n > 0 && x >= desde) {
                    x += n;
                    if (x >= limite) { if (!c.crudo.empty()) perdidas++; continue; }
                } else if (n < 0 && x >= desde) {
                    if (x < desde - n) continue;   // eliminada
                    x += n;
                }
            }
            nuevas.push_back(c);
        }
        celdas = std::move(nuevas);
        if (s == h && !filas) {
            std::map<int, int> anchos;
            for (auto& kv : ins.hojas[s].anchos) {
                int c = kv.first;
                if (c >= desde) {
                    if (n < 0 && c < desde - n) continue;
                    c += n;
                }
                if (c >= 0 && c < COLUMNAS) anchos[c] = kv.second;
            }
            ins.hojas[s].anchos = anchos;
        }
        if (s == h) {
            // las combinadas se corren; las que pierden filas o columnas se achican
            std::vector<Combinada> nuevas;
            for (Combinada m : ins.hojas[s].combinadas) {
                int& a = filas ? m.f1 : m.c1;
                int& b = filas ? m.f2 : m.c2;
                if (n > 0) {
                    if (a >= desde) a += n;
                    if (b >= desde) b = std::min(b + n, limite - 1);
                    if (a >= limite) continue;
                } else {
                    int fin = desde - n;   // primera que queda despues de las eliminadas
                    a = a < desde ? a : (a >= fin ? a + n : desde);
                    b = b < desde ? b : (b >= fin ? b + n : desde - 1);
                    if (b < a) continue;
                }
                if (m.f1 == m.f2 && m.c1 == m.c2) continue;
                nuevas.push_back(m);
            }
            ins.hojas[s].combinadas = std::move(nuevas);
        }
    }
    restaurar(ins);
    return perdidas;
}

std::string Libro::desplazar(const std::string& texto, int df, int dc) const {
    if (texto.size() < 2 || texto[0] != '=') return texto;
    Formula fx = Formula::compilar(texto.substr(1), regional);
    if (!fx.valida()) return texto;
    return "=" + fx.desplazada(df, dc, regional);
}

// ---- numeros y texto ---------------------------------------------------------------------

bool Libro::esNumero(const std::string& texto, double& out) const {
    std::string s = recortar(texto);
    if (s.empty()) return false;
    bool porcentaje = false, negativo = false;
    if (s.back() == '%') { porcentaje = true; s = recortar(s.substr(0, s.size() - 1)); }
    if (!s.empty() && (s[0] == '-' || s[0] == '+')) { negativo = s[0] == '-'; s = recortar(s.substr(1)); }
    if (!s.empty() && s[0] == '$') s = recortar(s.substr(1));
    if (s.empty() || s.find_first_not_of("0123456789.,eE+-") != std::string::npos) return false;   // descarta nan, inf, 0x..

    // Separadores de miles: se aceptan solo si agrupan de a tres ("1,234,567.5").
    char dec = regional.decimal(), miles = regional.comaDecimal ? '.' : ',';
    size_t pdec = s.find(dec);
    std::string entera = pdec == std::string::npos ? s : s.substr(0, pdec);
    if (entera.find(miles) != std::string::npos) {
        size_t ultimo = entera.size();
        for (size_t i = entera.size(); i-- > 0;) {
            if (entera[i] != miles) continue;
            if (ultimo - i - 1 != 3 || i == 0) {
                // en paises con coma decimal se acepta "3.5" como decimal si no agrupa de a tres
                if (regional.comaDecimal && pdec == std::string::npos && entera.find(miles) == entera.rfind(miles)) {
                    entera[i] = '.';
                    goto convertir;
                }
                return false;
            }
            ultimo = i;
        }
        entera.erase(std::remove(entera.begin(), entera.end(), miles), entera.end());
    }
convertir:
    {
        std::string t = entera;
        if (pdec != std::string::npos) t += "." + s.substr(pdec + 1);
        if (t.find(',') != std::string::npos || std::count(t.begin(), t.end(), '.') > 1) return false;
        char* fin = nullptr;
        double d = std::strtod(t.c_str(), &fin);
        if (fin != t.c_str() + t.size() || !std::isfinite(d)) return false;
        if (negativo) d = -d;
        if (porcentaje) d /= 100;
        out = d;
        return true;
    }
}

static std::string conMiles(const std::string& entera, char sep) {
    std::string r;
    int n = 0;
    for (size_t i = entera.size(); i-- > 0;) {
        if (n && n % 3 == 0 && std::isdigit(static_cast<unsigned char>(entera[i]))) r.insert(r.begin(), sep);
        r.insert(r.begin(), entera[i]);
        n++;
    }
    return r;
}

std::string Libro::numeroATexto(double v, const Formato& fmt) const {
    char buf[64];
    char dec = regional.decimal(), miles = regional.comaDecimal ? '.' : ',';
    auto fijo = [&](double x, int decimales, bool agrupar) {
        std::snprintf(buf, sizeof buf, "%.*f", std::max(0, std::min(decimales, 10)), std::fabs(x));
        std::string s = buf, entera = s, frac;
        size_t p = s.find('.');
        if (p != std::string::npos) { entera = s.substr(0, p); frac = s.substr(p + 1); }
        if (agrupar) entera = conMiles(entera, miles);
        std::string r = entera + (frac.empty() ? "" : std::string(1, dec) + frac);
        bool cero = r.find_first_not_of("0.,") == std::string::npos;
        return (x < 0 && !cero ? "-" : "") + r;
    };
    switch (fmt.tipo) {
        case Formato::NUMERO: return fijo(v, fmt.decimales, true);
        case Formato::PORCENTAJE: return fijo(v * 100, fmt.decimales, true) + "%";
        case Formato::MONEDA: {
            std::string s = fijo(v, fmt.decimales, true);
            return s[0] == '-' ? "-$" + s.substr(1) : "$" + s;
        }
        case Formato::FECHA: {
            // dias desde 30/12/1899
            time_t t = static_cast<time_t>((std::floor(v) - 25569) * 86400.0);
            tm d;
            plataforma::tiempoUtc(t, d);
            std::snprintf(buf, sizeof buf, "%02d/%02d/%04d", d.tm_mday, d.tm_mon + 1, d.tm_year + 1900);
            return buf;
        }
        default: break;
    }
    std::snprintf(buf, sizeof buf, "%.10g", v == 0 ? 0.0 : v);
    std::string s = buf;
    if (dec != '.') std::replace(s.begin(), s.end(), '.', dec);
    return s;
}

std::string Libro::mostrar(int h, int f, int c) {
    Celda* x = buscar(h, f, c);
    if (!x || x->crudo.empty()) return "";
    Valor v = valor(h, f, c);
    switch (v.tipo) {
        case Valor::VACIO: return "";
        case Valor::TEXTO: case Valor::ERROR: return v.txt;
        case Valor::LOGICO: return v.num ? "VERDADERO" : "FALSO";
        case Valor::NUMERO: break;
    }
    if (x->fmt.tipo == Formato::GENERAL) {
        if (!x->formula) return recortar(x->crudo);   // numero escrito a mano: se ve como se escribio
        if (x->formula->esFecha()) return numeroATexto(v.num, Formato{Formato::FECHA});
    }
    return numeroATexto(v.num, x->fmt);
}

// ---- CSV -------------------------------------------------------------------------------------

std::string Libro::aCsv(int h, char sep) const {
    int maxF, maxC;
    areaUsada(h, maxF, maxC);
    std::string out;
    for (int f = 0; f <= maxF; f++) {
        for (int c = 0; c <= maxC; c++) {
            if (c > 0) out += sep;
            const std::string& s = crudo(h, f, c);
            if (s.find_first_of(std::string(1, sep) + "\"\n\r") == std::string::npos) { out += s; continue; }
            out += '"';
            for (char ch : s) { if (ch == '"') out += '"'; out += ch; }
            out += '"';
        }
        out += '\n';
    }
    return out;
}

int Libro::deCsv(int h, const std::string& datos, char sep) {
    // en UTF-8 aunque venga en Latin-1 o UTF-16 (y sin el BOM que agrega Excel):
    // si no, la hoja guardaria un ODS que otros programas no abren
    const std::string csv = utf8::deArchivo(datos);
    size_t i = 0;
    if (!sep) {
        // el separador que mas aparece en la primera linea (fuera de comillas)
        int comas = 0, puntoComas = 0, tabs = 0;
        bool q = false;
        for (size_t k = i; k < csv.size() && (q || (csv[k] != '\n' && csv[k] != '\r')); k++) {
            if (csv[k] == '"') q = !q;
            else if (!q) { comas += csv[k] == ','; puntoComas += csv[k] == ';'; tabs += csv[k] == '\t'; }
        }
        sep = (tabs > comas && tabs > puntoComas) ? '\t' : (puntoComas > comas ? ';' : ',');
    }
    // vaciar la hoja (conservando su nombre)
    std::string nombre = hojas_[h].nombre;
    for (auto& kv : hojas_[h].celdas) if (kv.second.formula) desregistrar(h, static_cast<int>(kv.first >> 10), static_cast<int>(kv.first & 0x3ff), *kv.second.formula);
    hojas_[h].celdas.clear();
    hojas_[h].anchos.clear();
    hojas_[h].combinadas.clear();

    int descartadas = 0, f = 0, c = 0;
    std::string campo;
    bool comillas = false;
    auto cerrarCampo = [&]() {
        if (!campo.empty()) {
            if (dentro(f, c)) poner(h, f, c, campo);
            else descartadas++;
        }
        campo.clear();
        c++;
    };
    auto cerrarFila = [&]() { cerrarCampo(); f++; c = 0; };
    for (; i < csv.size(); i++) {
        char ch = csv[i];
        if (comillas) {
            if (ch == '"') {
                if (i + 1 < csv.size() && csv[i + 1] == '"') { campo += '"'; i++; }
                else comillas = false;
            } else campo += ch;
        } else if (ch == '"' && campo.empty()) {
            comillas = true;
        } else if (ch == sep) {
            cerrarCampo();
        } else if (ch == '\r') {
            if (i + 1 < csv.size() && csv[i + 1] == '\n') i++;
            cerrarFila();
        } else if (ch == '\n') {
            cerrarFila();
        } else {
            campo += ch;
        }
    }
    if (!campo.empty() || c > 0) cerrarFila();   // ultima linea sin salto de linea
    return descartadas;
}
