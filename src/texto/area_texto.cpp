#include "area_texto.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/Fl_Window.H>
#include <FL/platform.H>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include "doc_texto.h"

namespace {

const double PRESUPUESTO_FONDO = 0.015;   // segundos de maquetado por vuelta en segundo plano

double ahora() {
    // reloj suficiente para repartir el trabajo en segundo plano
    return static_cast<double>(std::clock()) / CLOCKS_PER_SEC;
}

bool esEspacio(char c) { return c == ' ' || c == '\t' || c == '\n'; }
// donde se cortan las palabras para Ctrl+flechas y Ctrl+Borrar: fin de parrafo o de celda
bool corta(char c) { return c == '\n' || c == estilo::CELDA; }

// Avanza un caracter UTF-8 dentro de s.
int sigUtf8(const std::string& s, int i) {
    i++;
    while (i < static_cast<int>(s.size()) && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) i++;
    return i;
}

}  // namespace

AreaTexto::AreaTexto(int x, int y, int w, int h) : Fl_Group(x, y, w, h) {
    int sb = Fl::scrollbar_size();
    barra_ = new Fl_Scrollbar(x + w - sb, y, sb, h);
    barra_->type(FL_VERTICAL);
    barra_->clear_visible_focus();
    barra_->callback(cb_barra, this);
    end();
    resizable(nullptr);
    box(FL_NO_BOX);
    tabla_.resize(estilo::CANT_ESTILOS);
    metricas_.assign(estilo::CANT_ESTILOS, Metrica{17, 4});
    anchos_.resize(estilo::CANT_ESTILOS);
}

AreaTexto::~AreaTexto() {
    Fl::remove_timeout(cb_fondo, this);
    Fl::remove_timeout(cb_autodesplazar, this);
    if (texto_) texto_->remove_modify_callback(cb_texto, this);
}

void AreaTexto::buffer(Fl_Text_Buffer* texto, Fl_Text_Buffer* estilos) {
    if (texto_) texto_->remove_modify_callback(cb_texto, this);
    texto_ = texto;
    estilosBuf_ = estilos;
    if (texto_) texto_->add_modify_callback(cb_texto, this);
    reconstruir();
}

void AreaTexto::estilos(const EstiloVista* tabla, int cantidad, int tamanoBase) {
    tabla_.assign(tabla, tabla + cantidad);
    metricas_.resize(cantidad);
    anchos_.assign(cantidad, {});
    tamanoBase_ = tamanoBase;
    fl_open_display();   // para medir hace falta la conexion con la pantalla
    for (int i = 0; i < cantidad; i++) {
        fl_font(tabla_[i].fuente, tabla_[i].tamano);
        metricas_[i] = {static_cast<int>(fl_height() * 1.1 + 0.5), fl_descent()};
    }
    fl_font(tabla_[0].fuente, tabla_[0].tamano);
    const char* muestra = "abcdefghijklmnopqrstuvwxyz ABCDEFGHIJ 0123456789";
    anchoByte_ = fl_width(muestra) / std::strlen(muestra);
    anchoTab_ = std::max(8, static_cast<int>(8 * anchoByte_ + 0.5));
    invalidarTodo();
}

void AreaTexto::ponerFinal(int tipo, int formato) {
    if (tipo == tipoFinal_ && formato == formatoFinal_) return;
    tipoFinal_ = tipo;
    formatoFinal_ = formato;
    if (!pars_.empty()) invalidar(largo_, largo_);
}

// ---- estructura de parrafos ------------------------------------------------------

void AreaTexto::reconstruir() {
    pars_.clear();
    Parrafo p;
    p.inicio = 0;
    pars_.push_back(p);
    largo_ = texto_ ? texto_->length() : 0;
    for (int i = 0; i < largo_; i++) {
        if (texto_->byte_at(i) == '\n') {
            p.inicio = i + 1;
            pars_.push_back(p);
        }
    }
    cursor_ = std::min(cursor_, largo_);
    ancla_ = std::min(ancla_, largo_);
    primero_ = 0;
    despl_ = 0;
    pendIni_ = pendFin_ = -1;
    ysSucio_ = true;
    fondoSig_ = 0;
    Fl::remove_timeout(cb_fondo, this);
    Fl::add_timeout(0.05, cb_fondo, this);
    redraw();
}

void AreaTexto::cb_texto(int pos, int nIns, int nDel, int, const char* borrado, void* v) {
    AreaTexto* a = static_cast<AreaTexto*>(v);
    if (!nIns && !nDel) { a->redraw(); return; }   // cambio de seleccion
    a->cambioTexto(pos, nIns, nDel, borrado);
}

void AreaTexto::cambioTexto(int pos, int nIns, int nDel, const char* borrado) {
    auto ajustar = [&](int& p) {
        if (p > pos) {
            if (p < pos + nDel) p = pos;
            else p += nIns - nDel;
        }
    };
    ajustar(cursor_);
    ajustar(ancla_);
    if (pendIni_ >= 0) { ajustar(pendIni_); ajustar(pendFin_); }
    if (pars_.empty() || (nDel && !borrado) || nDel >= largo_) { reconstruir(); return; }

    int k = indiceDe(pos);   // con la estructura vieja: lo anterior a pos no cambio
    int nlB = 0;
    for (int i = 0; i < nDel; i++) if (borrado[i] == '\n') nlB++;
    std::vector<int> nuevos;
    for (int q = pos; q < pos + nIns; q++) if (texto_->byte_at(q) == '\n') nuevos.push_back(q + 1);

    int delta = nIns - nDel;
    nlB = std::min(nlB, static_cast<int>(pars_.size()) - 1 - k);
    pars_.erase(pars_.begin() + k + 1, pars_.begin() + k + 1 + nlB);
    for (size_t j = k + 1; j < pars_.size(); j++) pars_[j].inicio += delta;
    std::vector<Parrafo> agregados(nuevos.size());
    for (size_t i = 0; i < nuevos.size(); i++) {
        agregados[i].inicio = nuevos[i];
        agregados[i].alto = pars_[k].alto;   // estimacion hasta maquetarlo
    }
    pars_.insert(pars_.begin() + k + 1, agregados.begin(), agregados.end());
    pars_[k].listo = false;
    // el de abajo: si este parrafo pasa a ser (o deja de ser) fila, cambia su espacio de antes
    size_t sig = k + 1 + agregados.size();
    if (sig < pars_.size()) pars_[sig].listo = false;
    largo_ = texto_->length();

    int dif = static_cast<int>(nuevos.size()) - nlB;
    if (primero_ > k + nlB) primero_ += dif;
    else if (primero_ > k) { primero_ = k; despl_ = 0; }
    if (fondoSig_ > k) fondoSig_ = k;
    ysSucio_ = true;
    if (pendIni_ >= 0) {
        int a = pendIni_, b = pendFin_;
        pendIni_ = pendFin_ = -1;
        invalidar(a, b);
    }
    Fl::remove_timeout(cb_fondo, this);
    Fl::add_timeout(0.3, cb_fondo, this);
    redraw();
}

void AreaTexto::invalidar(int ini, int fin) {
    if (pars_.empty()) return;
    int a = indiceDe(std::clamp(ini, 0, largo_)), b = indiceDe(std::clamp(fin, 0, largo_));
    for (int k = a; k <= b; k++) pars_[k].listo = false;
    if (fondoSig_ > a) fondoSig_ = a;
    ysSucio_ = true;
    redraw();
}

void AreaTexto::invalidarTodo() {
    for (Parrafo& p : pars_) { p.listo = false; p.alto = 0; }
    anchoCol_ = anchoColumna();
    ysSucio_ = true;
    fondoSig_ = 0;
    Fl::remove_timeout(cb_fondo, this);
    Fl::add_timeout(0.05, cb_fondo, this);
    redraw();
}

void AreaTexto::redisplay_range(int ini, int fin) {
    if (!texto_) return;
    if (largo_ != texto_->length()) {
        // el texto cambio y todavia no nos enteramos (el Editor recibe el aviso antes)
        if (pendIni_ < 0) { pendIni_ = ini; pendFin_ = fin; }
        else { pendIni_ = std::min(pendIni_, ini); pendFin_ = std::max(pendFin_, fin); }
        return;
    }
    invalidar(ini, fin);
}

// Maqueta de a poco lo que no se ve, para que la barra de desplazamiento sea exacta.
void AreaTexto::cb_fondo(void* v) {
    AreaTexto* a = static_cast<AreaTexto*>(v);
    int n = static_cast<int>(a->pars_.size());
    if (!a->texto_ || a->fondoSig_ >= n) return;
    if (!a->visible_r()) { Fl::repeat_timeout(0.5, cb_fondo, v); return; }
    double fin = ahora() + PRESUPUESTO_FONDO;
    while (a->fondoSig_ < n && ahora() < fin) {
        if (!a->pars_[a->fondoSig_].listo) a->maquetar(a->fondoSig_);
        a->fondoSig_++;
    }
    a->ysSucio_ = true;
    a->actualizarBarra();
    if (a->fondoSig_ < n) Fl::repeat_timeout(0.02, cb_fondo, v);
}

// ---- geometria -------------------------------------------------------------------

int AreaTexto::relleno() const { return std::max(8, tamanoBase_ * 2); }
int AreaTexto::anchoUtil() const { return w() - Fl::scrollbar_size(); }

// La columna mide lo que el texto impreso (unas 43 letras de alto por linea), pero
// si la ventana es angosta se ajusta a ella.
int AreaTexto::anchoColumna() const {
    int pagina = tamanoBase_ * 43;
    int disp = anchoUtil() - 2 * relleno();
    return std::max(40, std::min(pagina, disp));
}

int AreaTexto::xColumna() const { return x() + (anchoUtil() - anchoCol_) / 2; }

int AreaTexto::espacioAntes(int tipo, bool lista) const {
    if (tipo != estilo::NORMAL) return static_cast<int>(tamanoBase_ * 0.9 + 0.5);
    return static_cast<int>(tamanoBase_ * (lista ? 0.15 : 0.35) + 0.5);
}

int AreaTexto::altoBloque(int k) {
    Parrafo& p = pars_[k];
    if (!p.listo && p.alto <= 0) {
        p.alto = estimar(k);
        p.antes = espacioAntes(tipoDe(k), false);
    }
    return (k == 0 ? tamanoBase_ : p.antes) + p.alto;
}

void AreaTexto::calcularYs() {
    int n = static_cast<int>(pars_.size());
    ys_.resize(n + 1);
    int y = 0;
    for (int k = 0; k < n; k++) { ys_[k] = y; y += altoBloque(k); }
    ys_[n] = y;
    ysSucio_ = false;
}

int AreaTexto::indiceDe(int pos) const {
    auto it = std::upper_bound(pars_.begin(), pars_.end(), pos,
                               [](int p, const Parrafo& q) { return p < q.inicio; });
    int k = static_cast<int>(it - pars_.begin()) - 1;
    return std::max(0, k);
}

int AreaTexto::finDe(int k) const {
    return k + 1 < static_cast<int>(pars_.size()) ? pars_[k + 1].inicio - 1 : largo_;
}

int AreaTexto::tipoDe(int k) const {
    int ini = pars_[k].inicio, fin = finDe(k);
    if (fin > ini) return estilo::parrafo(estilosBuf_->byte_at(ini));
    if (fin < largo_) return estilo::parrafo(estilosBuf_->byte_at(fin));
    return tipoFinal_;
}

int AreaTexto::formatoDe(int k) const {
    int fin = finDe(k);
    return fin < largo_ ? estilo::formato(estilosBuf_->byte_at(fin)) : formatoFinal_;
}

// 1,25 cm de la hoja impresa (43 letras de ancho, como la columna), sin pasarse
// de un sexto de la columna si la ventana es angosta.
int AreaTexto::anchoSangria() const {
    return std::min(static_cast<int>(tamanoBase_ * 3.2 + 0.5), std::max(8, anchoCol_ / 6));
}

std::string AreaTexto::textoDe(int k) const {
    int ini = pars_[k].inicio, fin = finDe(k);
    if (fin <= ini) return std::string();
    char* t = texto_->text_range(ini, fin);
    std::string r(t, fin - ini);
    free(t);
    return r;
}

std::string AreaTexto::estilosDe(int k) const {
    int ini = pars_[k].inicio, fin = finDe(k);
    if (fin <= ini) return std::string();
    char* t = estilosBuf_->text_range(ini, fin);
    std::string r(t, fin - ini);
    free(t);
    r.resize(fin - ini, 'A');   // por si el buffer de estilos quedo corto un momento
    return r;
}

int AreaTexto::medir(char estilo, const char* s, int n) {
    int i = estilo::indiceVista(estilo);
    std::string clave(s, n);
    auto& cache = anchos_[i];
    auto it = cache.find(clave);
    if (it != cache.end()) return it->second;
    fl_font(tabla_[i].fuente, tabla_[i].tamano);
    int w = static_cast<int>(fl_width(s, n) + 0.5);
    if (cache.size() > 20000) cache.clear();   // tope de memoria
    cache.emplace(std::move(clave), w);
    return w;
}

int AreaTexto::estimar(int k) const {
    int largo = finDe(k) - pars_[k].inicio;
    int lineas = std::max(1, static_cast<int>(std::ceil(largo * anchoByte_ / std::max(40, anchoCol_))));
    double f = estilo::factorInterlineado(estilo::interlineadoDe(formatoDe(k)));
    return static_cast<int>(lineas * metricas_[tipoDe(k) * 12].alto * f);
}

// Corta t[i0, i1) en lineas de "ancho" pixeles: por palabras, y una palabra mas
// ancha que la linea a la fuerza. Despues ubica cada linea segun la alineacion.
// primera: donde empieza la primera linea; sangria: donde empiezan las demas (las
// dos relativas a xIzq). Agrega las piezas a P y las lineas a "lineas" desde la
// altura y0; devuelve la altura donde terminan.
int AreaTexto::cortarLineas(const std::string& t, const std::string& s, int i0, int i1, int ancho, int xIzq,
                            int primera, int sangria, int alin, double factor, int tipo, int celda, int y0,
                            std::vector<Pieza>& Ptodas, std::vector<Linea>& lineas) {
    // piezas: [palabra + espacios], tabulador, o lo que cambia de estilo
    std::vector<Pieza> P;
    for (int i = i0; i < i1;) {
        int j = i + 1;
        if (t[i] != '\t') {
            bool esp = t[i] == ' ';
            while (j < i1 && s[j] == s[i] && t[j] != '\t') {
                if (t[j] == ' ') esp = true;
                else if (esp) break;
                j++;
            }
        }
        P.push_back({i, j, 0, 0, s[i]});
        i = j;
    }

    auto anchoEsp = [&](char e) { return medir(e, " ", 1); };
    auto espaciosFinales = [&](const Pieza& q) {
        int c = 0;
        for (int i = q.fin - 1; i >= q.ini && t[i] == ' '; i--) c++;
        return c;
    };
    auto corte = [&](const Pieza& q) { return t[q.fin - 1] == ' ' || t[q.ini] == '\t'; };

    std::vector<double> xs, ws;
    std::vector<int> iniLinea{0};
    double x = primera, x0 = primera;
    size_t q = 0;
    while (q < P.size()) {
        Pieza& pc = P[q];
        double w;
        if (t[pc.ini] == '\t') w = (std::floor(x / anchoTab_) + 1) * anchoTab_ - x;
        else w = medir(pc.estilo, t.data() + pc.ini, pc.fin - pc.ini);
        double wt = t[pc.ini] == '\t' ? w : w - espaciosFinales(pc) * anchoEsp(pc.estilo);
        int l0 = iniLinea.back();
        if (x + wt > ancho + 0.5 && static_cast<int>(q) > l0) {
            // no entra: la linea se corta en el ultimo espacio (o antes de esta pieza)
            int m = static_cast<int>(q) - 1;
            while (m >= l0 && !corte(P[m])) m--;
            int nueva = m >= l0 ? m + 1 : static_cast<int>(q);
            iniLinea.push_back(nueva);
            x = x0 = sangria;
            q = nueva;
            xs.resize(nueva);
            ws.resize(nueva);
            continue;
        }
        if (x + wt > ancho + 0.5 && t[pc.ini] != '\t' && sigUtf8(t, pc.ini) < pc.fin) {
            // palabra mas ancha que la linea: se parte donde llegue
            const EstiloVista& ev = tabla_[estilo::indiceVista(pc.estilo)];
            fl_font(ev.fuente, ev.tamano);
            int c = sigUtf8(t, pc.ini);   // al menos una letra por linea
            for (int e = sigUtf8(t, c); e <= pc.fin;) {
                if (x + fl_width(t.data() + pc.ini, e - pc.ini) > ancho) break;
                c = e;
                if (e >= pc.fin) break;
                e = sigUtf8(t, e);
            }
            if (c < pc.fin) {
                Pieza resto = pc;
                resto.ini = c;
                P[q].fin = c;
                P.insert(P.begin() + q + 1, resto);
                w = medir(P[q].estilo, t.data() + P[q].ini, P[q].fin - P[q].ini);
            }
            xs.push_back(x);
            ws.push_back(w);
            q++;
            if (q < P.size()) {
                iniLinea.push_back(static_cast<int>(q));
                x = x0 = sangria;
            }
            continue;
        }
        xs.push_back(x);
        ws.push_back(w);
        x += w;
        q++;
    }

    // lineas: alto, base y alineacion
    int base = static_cast<int>(Ptodas.size());
    int y = y0;
    for (size_t li = 0; li < iniLinea.size(); li++) {
        int a = iniLinea[li];
        int b = li + 1 < iniLinea.size() ? iniLinea[li + 1] : static_cast<int>(P.size());
        bool ultima = li + 1 == iniLinea.size();
        Linea L;
        L.pieza0 = base + a;
        L.piezas = b - a;
        L.ini = a < b ? P[a].ini : i1;
        L.fin = ultima ? i1 : P[b].ini;
        L.celda = celda;
        L.ultima = ultima;
        int inicioX = li == 0 ? primera : sangria;
        // ancho de lo escrito, sin los espacios del final
        double finX = inicioX;
        int espacios = 0;
        bool hayTab = false;
        for (int i = a; i < b; i++) {
            if (t[P[i].ini] == '\t') { hayTab = true; finX = xs[i] + ws[i]; continue; }
            finX = xs[i] + ws[i] - espaciosFinales(P[i]) * anchoEsp(P[i].estilo);
            if (i + 1 < b && t[P[i].fin - 1] == ' ') espacios++;
        }
        double libre = ancho - finX;
        double desplaza = 0, extra = 0;
        if (alin == estilo::CENTRO) desplaza = libre / 2;
        else if (alin == estilo::DERECHA) desplaza = libre;
        else if (alin == estilo::JUSTIFICADO && !ultima && !hayTab && espacios > 0 && libre > 0) extra = libre / espacios;
        if (desplaza < 0) desplaza = 0;
        int alto = 0, desc = 0;
        int cuenta = 0;
        for (int i = a; i < b; i++) {
            double xi = xIzq + xs[i] + desplaza + extra * cuenta;
            P[i].x = static_cast<int>(xi + 0.5);
            P[i].ancho = static_cast<int>(xi + ws[i] + 0.5) - P[i].x;
            if (t[P[i].fin - 1] == ' ') cuenta++;
            const Metrica& me = metricas_[estilo::indiceVista(P[i].estilo)];
            alto = std::max(alto, me.alto);
            desc = std::max(desc, me.descenso);
        }
        if (a == b) {
            const Metrica& me = metricas_[tipo * 12];
            alto = me.alto;
            desc = me.descenso;
        }
        L.xIni = static_cast<int>(xIzq + inicioX + desplaza + 0.5);
        L.y = y;
        // interlineado: lo que se agrega va abajo del renglon (como en LibreOffice)
        L.abajo = static_cast<int>(alto * (factor - 1) + 0.5);
        L.alto = alto + L.abajo;
        L.base = alto - desc - (alto - static_cast<int>(alto / 1.1)) / 2;
        y += L.alto;
        lineas.push_back(L);
    }
    Ptodas.insert(Ptodas.end(), P.begin(), P.end());
    return y;
}

bool AreaTexto::esFilaK(int k) const {
    if (k < 0 || k >= static_cast<int>(pars_.size())) return false;
    for (int i = pars_[k].inicio, fin = finDe(k); i < fin; i++)
        if (texto_->byte_at(i) == estilo::CELDA) return true;
    return false;
}

int AreaTexto::margenCelda() const { return std::max(3, tamanoBase_ / 3); }

void AreaTexto::maquetar(int k) {
    Parrafo& p = pars_[k];
    if (anchoCol_ <= 0) anchoCol_ = anchoColumna();
    std::string t = textoDe(k), s = estilosDe(k);
    int n = static_cast<int>(t.size());
    int tipo = tipoDe(k), formato = formatoDe(k);
    int alin = estilo::alineacionDe(formato);
    std::vector<Pieza> P;
    p.lineas.clear();
    p.bordes.clear();

    if (estilo::esFila(t, 0, n)) {
        // fila de tabla: celdas del mismo ancho, con un margen adentro; las filas
        // seguidas van pegadas (comparten el borde)
        int nc = estilo::cantidadCeldas(t, 0, n);
        int m = margenCelda();
        for (int c = 0; c <= nc; c++) p.bordes.push_back(static_cast<int>(static_cast<long>(anchoCol_) * c / nc));
        int alto = 0, ini = 0;
        for (int c = 0; c < nc; c++) {
            int fin = static_cast<int>(t.find(estilo::CELDA, ini));
            if (fin < 0) fin = n;
            int ancho = std::max(8, p.bordes[c + 1] - p.bordes[c] - 2 * m);
            int y = cortarLineas(t, s, ini, fin, ancho, p.bordes[c] + m, 0, 0, alin, 1.0, tipo, c, m, P, p.lineas);
            alto = std::max(alto, y + m);
            ini = fin + 1;
        }
        p.alto = alto;
        p.antes = esFilaK(k - 1) ? 0 : espacioAntes(tipo, false);
    } else {
        double factor = estilo::factorInterlineado(estilo::interlineadoDe(formato));
        int numero = 0;
        int pref = static_cast<int>(estilo::prefijoLista(t, 0, &numero));
        if (numero && tipo != estilo::NORMAL) pref = 0;   // titulo numerado a mano
        // sangria del parrafo (las listas tienen la suya: la de la viñeta)
        int sangriaP = pref ? estilo::SIN_SANGRIA : estilo::sangriaDe(formato);
        int izq = estilo::sangriaEnNiveles(sangriaP) * anchoSangria();
        int primera = sangriaP == estilo::PRIMERA_LINEA ? anchoSangria() : 0;
        int ancho = std::max(40, anchoCol_ - izq);
        int sangria = pref ? medir(s[0], t.data(), pref) : 0;
        if (sangria > ancho / 2) sangria = 0;
        p.alto = cortarLineas(t, s, 0, n, ancho, izq, primera, sangria, alin, factor, tipo, -1, 0, P, p.lineas);
        p.antes = espacioAntes(tipo, pref > 0);
    }
    p.piezas = std::move(P);
    p.listo = true;
    ysSucio_ = true;
}

int AreaTexto::celdaEnX(const Parrafo& p, int x) const {
    int nc = static_cast<int>(p.bordes.size()) - 1;
    int c = 0;
    while (c + 1 < nc && x >= p.bordes[c + 1]) c++;
    return c;
}

int AreaTexto::lineaDeCelda(const Parrafo& p, int celda, bool ultima) const {
    int r = -1;
    for (size_t i = 0; i < p.lineas.size(); i++) {
        if (p.lineas[i].celda != celda) continue;
        r = static_cast<int>(i);
        if (!ultima) break;
    }
    return std::max(0, r);
}

int AreaTexto::lineaPorX(int k, int x, bool ultima) {
    if (!pars_[k].listo) maquetar(k);
    const Parrafo& p = pars_[k];
    if (!p.bordes.empty()) return lineaDeCelda(p, celdaEnX(p, x), ultima);
    return ultima ? static_cast<int>(p.lineas.size()) - 1 : 0;
}

// ---- desplazamiento --------------------------------------------------------------

void AreaTexto::normalizarDesplazamiento() {
    int n = static_cast<int>(pars_.size());
    if (!n) { primero_ = despl_ = 0; return; }
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        primero_ = std::clamp(primero_, 0, n - 1);
        while (despl_ < 0 && primero_ > 0) {
            primero_--;
            if (!pars_[primero_].listo) maquetar(primero_);
            despl_ += altoBloque(primero_);
        }
        if (despl_ < 0) despl_ = 0;
        while (primero_ < n - 1) {
            if (!pars_[primero_].listo) maquetar(primero_);
            int a = altoBloque(primero_);
            if (despl_ < a) break;
            despl_ -= a;
            primero_++;
        }
        // que no quede hueco abajo si hay texto arriba
        int visto = -despl_;
        for (int k = primero_; k < n && visto < h(); k++) {
            if (!pars_[k].listo) maquetar(k);
            visto += altoBloque(k);
        }
        visto += tamanoBase_;
        if (visto >= h() || (primero_ == 0 && despl_ == 0)) break;
        despl_ -= h() - visto;
    }
}

void AreaTexto::desplazar(int dy) {
    despl_ += dy;
    normalizarDesplazamiento();
    redraw();
}

void AreaTexto::actualizarBarra() {
    if (pars_.empty()) return;
    if (ysSucio_) calcularYs();
    int total = ys_.back() + tamanoBase_;
    int pos = ys_[std::min(primero_, static_cast<int>(ys_.size()) - 1)] + despl_;
    barra_->value(pos, h(), 0, std::max(total, h()));
    barra_->linesize(std::max(1, metricas_[0].alto * 3));
}

void AreaTexto::cb_barra(Fl_Widget*, void* v) {
    AreaTexto* a = static_cast<AreaTexto*>(v);
    if (a->pars_.empty()) return;
    if (a->ysSucio_) a->calcularYs();
    int y = a->barra_->value();
    auto it = std::upper_bound(a->ys_.begin(), a->ys_.end() - 1, y);
    int k = std::max(0, static_cast<int>(it - a->ys_.begin()) - 1);
    a->primero_ = k;
    a->despl_ = y - a->ys_[k];
    a->normalizarDesplazamiento();
    a->redraw();
}

void AreaTexto::resize(int X, int Y, int W, int H) {
    int antes = anchoColumna();
    Fl_Group::resize(X, Y, W, H);
    int sb = Fl::scrollbar_size();
    barra_->resize(X + W - sb, Y, sb, H);
    if (anchoColumna() != antes || anchoCol_ != anchoColumna()) invalidarTodo();
}

// ---- dibujo ----------------------------------------------------------------------

void AreaTexto::draw() {
    if (damage() == FL_DAMAGE_CHILD) { update_child(*barra_); return; }
    int X = x(), Y = y(), W = anchoUtil(), H = h();
    if (!texto_ || pars_.empty()) {
        fl_rectf(X, Y, W, H, FL_WHITE);
        draw_child(*barra_);
        return;
    }
    if (anchoCol_ != anchoColumna()) invalidarTodo();
    normalizarDesplazamiento();
    int colX = xColumna(), pad = relleno();
    fl_push_clip(X, Y, W, H);
    fl_rectf(X, Y, W, H, fl_rgb_color(205, 205, 205));
    fl_rectf(colX - pad, Y, anchoCol_ + 2 * pad, H, FL_WHITE);

    int s0 = 0, s1 = 0;
    bool sel = texto_->selection_position(&s0, &s1) && s0 != s1;
    const Fl_Color colorSel = fl_rgb_color(178, 206, 245);
    int n = static_cast<int>(pars_.size());
    int yy = Y - despl_;
    for (int k = primero_; k < n && yy < Y + H; k++) {
        if (!pars_[k].listo) maquetar(k);
        Parrafo& p = pars_[k];
        int top = yy + (k == 0 ? tamanoBase_ : p.antes);
        yy = top + p.alto;
        if (yy < Y) continue;
        std::string t = textoDe(k);
        int fin = finDe(k);
        const int m = margenCelda();
        for (size_t li = 0; li < p.lineas.size(); li++) {
            const Linea& L = p.lineas[li];
            int ly = top + L.y;
            // en una fila las lineas de cada celda empiezan arriba: no se puede cortar antes
            if (L.celda < 0 && ly + L.alto < Y) continue;
            if (L.celda < 0 && ly > Y + H) break;
            bool ultima = li + 1 == p.lineas.size();
            // seleccion
            if (sel) {
                Lugar lg{k, static_cast<int>(li)};
                int lfin = p.inicio + L.fin;
                int a = std::max(s0, p.inicio + L.ini), b = std::min(s1, lfin);
                bool salto = ultima && s0 <= fin && s1 > fin;   // tambien el salto de linea
                // celda vacia (o linea sin texto) dentro de la seleccion
                bool cruza = L.celda >= 0 && s0 <= p.inicio + L.ini && s1 > lfin;
                if (a < b || salto || cruza) {
                    int xa = xDe(a < b ? a : (cruza ? p.inicio + L.ini : fin), lg);
                    int xb = a < b ? xDe(b, lg) : xa;
                    int derecha = L.celda >= 0 ? p.bordes[L.celda + 1] - m : anchoCol_;
                    if ((!L.ultima && s1 >= lfin) || cruza) xb = std::max(xb, derecha);   // sigue abajo o en otra celda
                    if (salto) xb += std::max(4, tamanoBase_ / 2);
                    fl_rectf(colX + xa, ly, xb - xa, L.alto, colorSel);
                }
            }
            // texto, juntando las piezas seguidas del mismo estilo
            for (int i = L.pieza0; i < L.pieza0 + L.piezas;) {
                const Pieza& a = p.piezas[i];
                int j = i + 1;
                int finX = a.x + a.ancho;
                while (j < L.pieza0 + L.piezas && p.piezas[j].estilo == a.estilo && p.piezas[j].x == finX &&
                       t[p.piezas[j].ini] != '\t' && t[a.ini] != '\t') {
                    finX = p.piezas[j].x + p.piezas[j].ancho;
                    j++;
                }
                int ini = a.ini, fn = p.piezas[j - 1].fin;
                i = j;
                if (t[ini] == '\t') continue;
                const EstiloVista& ev = tabla_[estilo::indiceVista(a.estilo)];
                fl_font(ev.fuente, ev.tamano);
                fl_color(ev.color);
                fl_draw(t.data() + ini, fn - ini, colX + a.x, ly + L.base);
                if (ev.subrayado || ev.ortografia) {
                    int sinEsp = fn;
                    while (sinEsp > ini && t[sinEsp - 1] == ' ') sinEsp--;
                    int w = static_cast<int>(fl_width(t.data() + ini, sinEsp - ini) + 0.5);
                    int yl = ly + L.base + std::max(1, fl_descent() / 2);
                    if (ev.subrayado) {
                        fl_line(colX + a.x, yl, colX + a.x + w, yl);
                    } else {
                        fl_color(FL_RED);
                        for (int xx = colX + a.x; xx < colX + a.x + w; xx += 4) {
                            fl_line(xx, yl + 1, xx + 2, yl - 1);
                            fl_line(xx + 2, yl - 1, std::min(xx + 4, colX + a.x + w), yl + 1);
                        }
                    }
                }
            }
        }
        if (!p.bordes.empty()) {
            // bordes de la fila (la de abajo pisa el borde de arriba de la siguiente)
            fl_color(fl_rgb_color(110, 110, 110));
            int x0 = colX + p.bordes.front(), x1 = colX + p.bordes.back() - 1;
            fl_line(x0, top, x1, top);
            fl_line(x0, top + p.alto, x1, top + p.alto);
            for (size_t c = 0; c < p.bordes.size(); c++) {
                int xc = c + 1 == p.bordes.size() ? x1 : colX + p.bordes[c];
                fl_line(xc, top, xc, top + p.alto);
            }
        }
    }

    // cursor
    if (Fl::focus() == this) {
        Lugar lg = lugarDe(cursor_);
        int cy;
        if (yDeLinea(lg, cy)) {
            const Linea& L = pars_[lg.k].lineas[lg.l];
            int cx = colX + xDe(cursor_, lg);
            fl_rectf(cx, cy, 2, L.alto - L.abajo, FL_BLACK);
            fl_set_spot(tabla_[0].fuente, tabla_[0].tamano, cx, cy, 2, L.alto - L.abajo, window());   // metodos de entrada
        }
    }
    fl_pop_clip();
    actualizarBarra();
    draw_child(*barra_);
}

// ---- cursor ------------------------------------------------------------------------

AreaTexto::Lugar AreaTexto::lugarDe(int pos) {
    int k = indiceDe(std::clamp(pos, 0, largo_));
    if (!pars_[k].listo) maquetar(k);
    const Parrafo& p = pars_[k];
    int off = pos - p.inicio;
    int l = 0;
    for (size_t i = 1; i < p.lineas.size(); i++)
        if (p.lineas[i].ini <= off) l = static_cast<int>(i);
    return {k, l};
}

int AreaTexto::xDe(int pos, Lugar lg) {
    const Parrafo& p = pars_[lg.k];
    const Linea& L = p.lineas[lg.l];
    int off = pos - p.inicio;
    if (L.piezas == 0 || off <= L.ini) return L.piezas ? p.piezas[L.pieza0].x : L.xIni;
    for (int i = L.pieza0; i < L.pieza0 + L.piezas; i++) {
        const Pieza& q = p.piezas[i];
        if (off >= q.fin) continue;
        if (off <= q.ini) return q.x;
        char* t = texto_->text_range(p.inicio + q.ini, p.inicio + off);
        const EstiloVista& ev = tabla_[estilo::indiceVista(q.estilo)];
        fl_font(ev.fuente, ev.tamano);
        int w = t[0] == '\t' ? q.ancho : static_cast<int>(fl_width(t, off - q.ini) + 0.5);
        free(t);
        return q.x + w;
    }
    const Pieza& u = p.piezas[L.pieza0 + L.piezas - 1];
    return u.x + u.ancho;
}

// Posicion mas cercana a x (relativa a la columna) dentro de una linea.
int AreaTexto::posEnLinea(Lugar lg, int x) {
    const Parrafo& p = pars_[lg.k];
    const Linea& L = p.lineas[lg.l];
    bool ultima = L.ultima;   // del parrafo o de la celda
    if (L.piezas == 0) return p.inicio + L.ini;
    if (x <= p.piezas[L.pieza0].x) return p.inicio + L.ini;
    std::string t = textoDe(lg.k);
    for (int i = L.pieza0; i < L.pieza0 + L.piezas; i++) {
        const Pieza& q = p.piezas[i];
        if (x >= q.x + q.ancho) continue;
        if (t[q.ini] == '\t') return p.inicio + (x < q.x + q.ancho / 2 ? q.ini : q.fin);
        const EstiloVista& ev = tabla_[estilo::indiceVista(q.estilo)];
        fl_font(ev.fuente, ev.tamano);
        int c = q.ini;
        double antes = 0;
        for (int e = sigUtf8(t, c); e <= q.fin; e = sigUtf8(t, e)) {
            double w = fl_width(t.data() + q.ini, e - q.ini);
            if (x < q.x + (antes + w) / 2) return p.inicio + c;
            c = e;
            antes = w;
            if (e >= q.fin) break;
        }
        int r = std::min(q.fin, L.fin);
        if (!ultima && r == L.fin) break;
        return p.inicio + r;
    }
    if (ultima) return p.inicio + L.fin;
    // fin de una linea cortada: antes del espacio (o de la ultima letra si se partio)
    int r = L.fin;
    if (r > L.ini && t[r - 1] == ' ') return p.inicio + r - 1;
    int a = r - 1;
    while (a > L.ini && (static_cast<unsigned char>(t[a]) & 0xC0) == 0x80) a--;
    return p.inicio + std::max(L.ini, a);
}

bool AreaTexto::yDeLinea(Lugar lg, int& y) {
    if (lg.k < primero_) return false;
    int yy = this->y() - despl_;
    for (int k = primero_; k <= lg.k; k++) {
        if (!pars_[k].listo) maquetar(k);
        int top = yy + (k == 0 ? tamanoBase_ : pars_[k].antes);
        if (k == lg.k) {
            y = top + pars_[k].lineas[lg.l].y;
            return y < this->y() + h() && y + pars_[k].lineas[lg.l].alto > this->y();
        }
        yy = top + pars_[k].alto;
        if (yy > this->y() + h()) return false;
    }
    return false;
}

bool AreaTexto::posDeXY(int mx, int my, int& pos) {
    pos = 0;
    if (pars_.empty()) return false;
    normalizarDesplazamiento();
    my = std::clamp(my, y(), y() + h() - 1);
    int xr = mx - xColumna();
    int n = static_cast<int>(pars_.size());
    int yy = y() - despl_;
    Lugar ultimo{primero_, 0};
    for (int k = primero_; k < n; k++) {
        if (!pars_[k].listo) maquetar(k);
        const Parrafo& p = pars_[k];
        int top = yy + (k == 0 ? tamanoBase_ : p.antes);
        if (!p.bordes.empty()) {
            // fila: la celda segun x, y dentro de ella la linea segun y
            int c = celdaEnX(p, xr);
            int l0 = lineaDeCelda(p, c, false), l1 = lineaDeCelda(p, c, true);
            ultimo = {k, l1};
            if (my < top + p.alto) {
                for (int li = l0; li <= l1; li++)
                    if (my < top + p.lineas[li].y + p.lineas[li].alto) { ultimo.l = li; break; }
                pos = posEnLinea(ultimo, xr);
                return true;
            }
            yy = top + p.alto;
            if (yy > y() + h()) break;
            continue;
        }
        for (size_t li = 0; li < p.lineas.size(); li++) {
            ultimo = {k, static_cast<int>(li)};
            if (my < top + p.lineas[li].y + p.lineas[li].alto) {
                pos = posEnLinea(ultimo, xr);
                return true;
            }
        }
        yy = top + p.alto;
        if (yy > y() + h()) break;
    }
    pos = posEnLinea(ultimo, xr);
    return true;
}

void AreaTexto::insert_position(int p) {
    cursor_ = std::clamp(p, 0, texto_ ? texto_->length() : 0);
    ancla_ = cursor_;
    xPreferida_ = -1;
    redraw();
    if (alMoverCursor) alMoverCursor();   // buscar, ir a la linea... (barra de estado y botones)
}

void AreaTexto::show_insert_position() {
    if (pars_.empty() || h() <= 0) return;
    normalizarDesplazamiento();
    Lugar lg = lugarDe(cursor_);
    const Parrafo& p = pars_[lg.k];
    const Linea& L = p.lineas[lg.l];
    int arriba = (lg.k == 0 ? tamanoBase_ : p.antes) + L.y;   // dentro del bloque
    if (lg.k < primero_ || (lg.k == primero_ && arriba < despl_)) {
        primero_ = lg.k;
        despl_ = lg.l == 0 ? 0 : arriba;
        normalizarDesplazamiento();
        redraw();
        return;
    }
    // ¿se ve entero? Se recorre desde arriba hasta una pantalla de distancia.
    int yy = -despl_;
    for (int k = primero_; k < lg.k && yy <= h(); k++) {
        if (!pars_[k].listo) maquetar(k);
        yy += altoBloque(k);
    }
    if (yy <= h() && yy + arriba + L.alto <= h()) return;
    // que la linea quede abajo de todo
    int falta = arriba + L.alto - h();
    primero_ = lg.k;
    despl_ = falta;
    normalizarDesplazamiento();
    redraw();
}

void AreaTexto::moverCursor(int pos, bool extender) {
    pos = std::clamp(pos, 0, texto_->length());
    if (extender) {
        int s0, s1;
        if (texto_->selection_position(&s0, &s1) && s0 != s1) {
            if (cursor_ == s1) ancla_ = s0;
            else if (cursor_ == s0) ancla_ = s1;
        } else {
            ancla_ = cursor_;
        }
        if (pos == ancla_) texto_->unselect();
        else texto_->select(std::min(ancla_, pos), std::max(ancla_, pos));
    } else {
        ancla_ = pos;
        texto_->unselect();
    }
    cursor_ = pos;
    xPreferida_ = -1;
    show_insert_position();
    redraw();
}

void AreaTexto::subirBajar(int dir) {
    Lugar lg = lugarDe(cursor_);
    int x = xPreferida_ >= 0 ? xPreferida_ : xDe(cursor_, lg);
    bool extender = Fl::event_state(FL_SHIFT) != 0;
    int pos;
    // en una fila se sube y se baja dentro de la celda; al salir de ella, a la
    // celda de la fila de al lado que esta en la misma x
    const std::vector<Linea>& ls = pars_[lg.k].lineas;
    int celda = ls[lg.l].celda;
    if (dir < 0) {
        if (lg.l > 0 && ls[lg.l - 1].celda == celda) pos = posEnLinea({lg.k, lg.l - 1}, x);
        else if (lg.k > 0) pos = posEnLinea({lg.k - 1, lineaPorX(lg.k - 1, x, true)}, x);
        else pos = 0;
    } else {
        if (lg.l + 1 < static_cast<int>(ls.size()) && ls[lg.l + 1].celda == celda) pos = posEnLinea({lg.k, lg.l + 1}, x);
        else if (lg.k + 1 < static_cast<int>(pars_.size())) pos = posEnLinea({lg.k + 1, lineaPorX(lg.k + 1, x, false)}, x);
        else pos = largo_;
    }
    moverCursor(pos, extender);
    xPreferida_ = x;
}

void AreaTexto::paginar(int dir) {
    Lugar lg = lugarDe(cursor_);
    int x = xPreferida_ >= 0 ? xPreferida_ : xDe(cursor_, lg);
    int cy;
    if (!yDeLinea(lg, cy)) cy = y();
    int antesP = primero_, antesD = despl_;
    desplazar(dir * std::max(metricas_[0].alto, h() - 2 * metricas_[0].alto));
    bool extender = Fl::event_state(FL_SHIFT) != 0;
    int pos;
    if (primero_ == antesP && despl_ == antesD) pos = dir > 0 ? largo_ : 0;
    else posDeXY(xColumna() + x, cy + 1, pos);
    moverCursor(pos, extender);
    xPreferida_ = x;
}

// ---- edicion -----------------------------------------------------------------------

void AreaTexto::insertarTexto(const char* t, int n) {
    std::string s(t, n);
    for (char& c : s) if (c == estilo::CELDA) c = ' ';   // el separador solo lo ponen las tablas
    int s0, s1;
    if (texto_->selection_position(&s0, &s1) && s0 != s1) {
        borrarRango(s0, s1);
        cursor_ = s0;
    }
    int pos = cursor_;
    // una celda es un solo parrafo
    if (enFila(pos)) for (char& c : s) if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    if (!s.empty()) texto_->insert(pos, s.data(), static_cast<int>(s.size()));
    cursor_ = ancla_ = pos + static_cast<int>(s.size());
    xPreferida_ = -1;
    show_insert_position();
}

// Lo que llega del portapapeles: una tabla de la hoja de calculo se pega como tabla
// (si no se esta dentro de otra).
void AreaTexto::pegarTexto(const char* t, int n) {
    int s0, s1;
    int pos = texto_->selection_position(&s0, &s1) && s0 != s1 ? s0 : cursor_;
    std::string filas;
    if (alPegarTabla && !enFila(pos) && tablaDeTsv(std::string(t, n), filas)) {
        alPegarTabla(filas);
        return;
    }
    insertarTexto(t, n);
}

bool AreaTexto::enFila(int pos) const {
    if (!texto_) return false;
    int ini = texto_->line_start(pos), fin = texto_->line_end(pos);
    for (int i = ini; i < fin; i++) if (texto_->byte_at(i) == estilo::CELDA) return true;
    return false;
}

bool AreaTexto::celdaEn(int pos, int& ini, int& fin) const {
    if (!enFila(pos)) return false;
    int ls = texto_->line_start(pos), le = texto_->line_end(pos);
    ini = pos;
    while (ini > ls && texto_->byte_at(ini - 1) != estilo::CELDA) ini--;
    fin = pos;
    while (fin < le && texto_->byte_at(fin) != estilo::CELDA) fin++;
    return true;
}

void AreaTexto::borrarSeleccion() {
    int s0, s1;
    if (!texto_->selection_position(&s0, &s1) || s0 == s1) return;
    borrarRango(s0, s1);
    cursor_ = ancla_ = s0;
    xPreferida_ = -1;
    show_insert_position();
}

// Borra [a, b) sin romper tablas:
// - de una fila que no se borra entera quedan los separadores (celdas vacias);
// - una fila se borra entera si el rango la tiene completa con su salto de linea
//   (o es lo ultimo del texto);
// - un salto de linea no se borra si uniria una fila con otro parrafo.
// Se borra de atras hacia adelante: es un solo paso de deshacer (mismo evento).
void AreaTexto::borrarRango(int a, int b) {
    texto_->unselect();
    if (a >= b) return;
    int largo = texto_->length();
    int L0 = texto_->line_start(a), E = texto_->line_end(b);
    char* r = texto_->text_range(L0, E);
    std::string T(r, E - L0);
    free(r);
    if (T.find(estilo::CELDA) == std::string::npos) { texto_->remove(a, b); return; }

    struct Lin { int ini, fin; bool fila, entera; };   // fin: donde esta su salto (o E)
    std::vector<Lin> lin;
    for (int i = L0;;) {
        int f = i;
        while (f < E && T[f - L0] != '\n') f++;
        Lin l{i, f, estilo::esFila(T, i - L0, f - L0), false};
        l.entera = l.fila && a <= i && (f < largo ? b > f : b >= f);
        lin.push_back(l);
        if (f >= E) break;
        i = f + 1;
    }
    std::vector<char> borrar(b - a, 1);
    for (size_t j = 0; j < lin.size(); j++) {
        const Lin& l = lin[j];
        if (l.fila && !l.entera)
            for (int i = std::max(a, l.ini); i < std::min(b, l.fin); i++)
                if (T[i - L0] == estilo::CELDA) borrar[i - a] = 0;
        if (l.fin >= a && l.fin < b && !l.entera) {
            // el salto de linea de l: queda si l es fila o si lo que sigue (sin las
            // filas que se borran enteras) es una fila
            size_t z = j + 1;
            while (z < lin.size() && lin[z].entera) z++;
            if (l.fila || (z < lin.size() && lin[z].fila)) borrar[l.fin - a] = 0;
        }
    }
    for (int i = b; i > a;) {
        if (!borrar[i - 1 - a]) { i--; continue; }
        int fin = i;
        while (i > a && borrar[i - 1 - a]) i--;
        texto_->remove(i, fin);
    }
}

// Borrar el salto de linea en "salto" une dos parrafos. Si alguno es fila de
// tabla, solo se puede cuando el otro es un parrafo vacio, que desaparece (si es
// el de abajo se borra su propio salto, asi la fila conserva el suyo). El parrafo
// vacio que queda al final, despues de una tabla, no se borra: es donde se sigue
// escribiendo.
bool AreaTexto::unirPermitido(int salto, int& qi, int& qf) {
    qi = salto;
    qf = salto + 1;
    int xIni = texto_->line_start(salto);
    int yIni = salto + 1, yFin = texto_->line_end(yIni);
    bool xFila = enFila(salto), yFila = yIni < texto_->length() && enFila(yIni);
    if (!xFila && !yFila) return true;
    if (!xFila && xIni == salto) return true;
    if (!yFila && yIni == yFin && yFin < texto_->length()) {
        qi = yFin;
        qf = yFin + 1;
        return true;
    }
    return false;
}

// Tab y Shift+Tab en una tabla: a la celda siguiente o anterior, con su texto
// seleccionado (lo que se escriba lo reemplaza). En la ultima celda, alTabFinal.
void AreaTexto::irACelda(int dir) {
    int ini, fin;
    if (!celdaEn(cursor_, ini, fin)) return;
    int ls = texto_->line_start(cursor_), le = texto_->line_end(cursor_);
    int destino;
    if (dir > 0) {
        if (fin < le) destino = fin + 1;
        else if (le < texto_->length() && enFila(le + 1)) destino = le + 1;
        else { if (alTabFinal) alTabFinal(); return; }
    } else {
        if (ini > ls) destino = ini - 1;
        else if (ls > 0 && enFila(ls - 1)) destino = ls - 1;
        else return;
    }
    int ci, cf;
    celdaEn(destino, ci, cf);
    if (ci == cf) { moverCursor(ci, false); return; }
    texto_->select(ci, cf);
    ancla_ = ci;
    cursor_ = cf;
    xPreferida_ = -1;
    show_insert_position();
    redraw();
}

void AreaTexto::insert(const char* t) { insertarTexto(t, static_cast<int>(std::strlen(t))); }

int AreaTexto::inicioPalabra(int pos) const {
    int p = pos;
    if (p > 0 && corta(texto_->byte_at(p - 1))) return p - 1;
    while (p > 0 && esEspacio(texto_->byte_at(p - 1)) && !corta(texto_->byte_at(p - 1))) p--;
    while (p > 0 && !esEspacio(texto_->byte_at(p - 1)) && !corta(texto_->byte_at(p - 1))) p--;
    return p;
}

int AreaTexto::finPalabra(int pos) const {
    int n = texto_->length(), p = pos;
    if (p < n && corta(texto_->byte_at(p))) return p + 1;
    while (p < n && !esEspacio(texto_->byte_at(p)) && !corta(texto_->byte_at(p))) p++;
    while (p < n && esEspacio(texto_->byte_at(p)) && !corta(texto_->byte_at(p))) p++;
    return p;
}

void AreaTexto::borrarHacia(int dir, bool palabra) {
    int s0, s1, qi, qf;
    if (texto_->selection_position(&s0, &s1) && s0 != s1) {
        borrarRango(s0, s1);
        cursor_ = ancla_ = s0;
    } else if (dir < 0) {
        if (cursor_ <= 0) return;
        int a = palabra ? inicioPalabra(cursor_) : texto_->prev_char(cursor_);
        int fin = cursor_;
        char c = texto_->byte_at(fin - 1);
        if (c == estilo::CELDA) return;   // principio de una celda: las celdas no se unen
        if (c == '\n' && fin - a == 1) {
            if (!unirPermitido(fin - 1, qi, qf)) return;
            texto_->remove(qi, qf);
            cursor_ = ancla_ = fin - 1;
        } else {
            texto_->remove(a, fin);
            cursor_ = ancla_ = a;
        }
    } else {
        if (cursor_ >= texto_->length()) return;
        int b = palabra ? finPalabra(cursor_) : texto_->next_char(cursor_);
        char c = texto_->byte_at(cursor_);
        if (c == estilo::CELDA) return;
        int pos = cursor_;
        if (c == '\n' && b - pos == 1) {
            if (!unirPermitido(pos, qi, qf)) return;
            texto_->remove(qi, qf);
        } else {
            texto_->remove(pos, b);
        }
        cursor_ = ancla_ = pos;
    }
    xPreferida_ = -1;
    show_insert_position();
}

void AreaTexto::copiar() {
    int s0, s1;
    if (!texto_->selection_position(&s0, &s1) || s0 == s1) return;
    char* t = texto_->selection_text();
    std::string s = estilo::celdasComoTab(t);   // las celdas viajan como en una hoja de calculo
    free(t);
    Fl::copy(s.c_str(), static_cast<int>(s.size()), 1);
}

void AreaTexto::cortar() {
    int s0, s1;
    if (!texto_->selection_position(&s0, &s1) || s0 == s1) return;
    copiar();
    borrarHacia(-1, false);
}

void AreaTexto::pegar() { Fl::paste(*this, 1); }

void AreaTexto::seleccionarTodo() {
    texto_->select(0, texto_->length());
    ancla_ = 0;
    cursor_ = texto_->length();
    redraw();
}

// ---- eventos -----------------------------------------------------------------------

int AreaTexto::manejarTecla() {
    int k = Fl::event_key();
    int st = Fl::event_state();
    bool shift = st & FL_SHIFT, ctrl = st & FL_CTRL, alt = st & FL_ALT, meta = st & FL_META;
    int s0 = 0, s1 = 0;
    bool sel = texto_->selection_position(&s0, &s1) && s0 != s1;
    // una letra que no es ASCII (á, ñ, €...) es texto aunque el codigo de tecla coincida
    // con una tecla especial
    bool letra = Fl::event_length() > 0 && (static_cast<unsigned char>(Fl::event_text()[0]) & 0x80);
    if (!letra) switch (k) {
        case FL_Menu:
        case FL_F + 10:
            if (k == FL_F + 10 && !shift) return 0;
            if (alMenu) {
                // el menu sale debajo del cursor
                Lugar lg = lugarDe(cursor_);
                int cy;
                if (!yDeLinea(lg, cy)) { show_insert_position(); lg = lugarDe(cursor_); if (!yDeLinea(lg, cy)) cy = y(); }
                const Linea& L = pars_[lg.k].lineas[lg.l];
                alMenu(xColumna() + xDe(cursor_, lg), cy + L.alto);
            }
            return 1;
        case FL_Left:
            if (alt || meta) return 0;
            if (sel && !shift) moverCursor(s0, false);
            else moverCursor(ctrl ? inicioPalabra(cursor_) : (cursor_ > 0 ? texto_->prev_char(cursor_) : 0), shift);
            return 1;
        case FL_Right:
            if (alt || meta) return 0;
            if (sel && !shift) moverCursor(s1, false);
            else moverCursor(ctrl ? finPalabra(cursor_) : (cursor_ < largo_ ? texto_->next_char(cursor_) : largo_), shift);
            return 1;
        case FL_Up:
        case FL_Down:
            if (ctrl || alt || meta) return 0;
            subirBajar(k == FL_Up ? -1 : 1);
            return 1;
        case FL_Home:
        case FL_End: {
            if (alt || meta) return 0;
            int pos;
            if (ctrl) pos = k == FL_Home ? 0 : largo_;
            else {
                Lugar lg = lugarDe(cursor_);
                const Parrafo& p = pars_[lg.k];
                const Linea& L = p.lineas[lg.l];
                if (k == FL_Home) pos = p.inicio + L.ini;
                else if (L.ultima) pos = p.inicio + L.fin;
                else pos = posEnLinea(lg, anchoCol_ * 4);
            }
            moverCursor(pos, shift);
            return 1;
        }
        case FL_Page_Up:
        case FL_Page_Down:
            if (alt || meta) return 0;
            paginar(k == FL_Page_Up ? -1 : 1);
            return 1;
        case FL_BackSpace:
            if (alt || meta) return 0;
            borrarHacia(-1, ctrl);
            return 1;
        case FL_Delete:
            if (alt || meta) return 0;
            if (shift && !ctrl) cortar();
            else borrarHacia(1, ctrl);
            return 1;
        case FL_Insert:
            if (ctrl) copiar();
            else if (shift) pegar();
            return 1;
        case FL_Enter:
        case FL_KP_Enter:
            if (ctrl || alt || meta) return 0;
            if (!shift && alEnter && alEnter()) return 1;
            if (enFila(cursor_)) return 1;   // una celda no tiene saltos de linea
            insertarTexto("\n", 1);
            return 1;
        case FL_Tab:
            if (ctrl || alt || meta) return 0;
            if (enFila(cursor_)) { irACelda(shift ? -1 : 1); return 1; }
            if (shift) return 0;
            insertarTexto("\t", 1);
            return 1;
        case FL_Escape:
            return 0;
    }
    if (ctrl || meta) return 0;   // atajos de los menus
    if (alt && Fl::event_length() == 1 && static_cast<unsigned char>(Fl::event_text()[0]) < 128) return 0;
    int del = 0;
    if (Fl::compose(del)) {
        if (del) {
            int a = std::max(0, cursor_ - del);
            texto_->select(a, cursor_);
        }
        if (Fl::event_length()) insertarTexto(Fl::event_text(), Fl::event_length());
        else if (del) borrarHacia(-1, false);
        return 1;
    }
    return 0;
}

void AreaTexto::seleccionarArrastre(int pos) {
    int a, b;
    if (modoArrastre_ == 1) {
        a = std::min(arrastreIni_, texto_->word_start(pos));
        b = std::max(arrastreFin_, texto_->word_end(pos));
    } else if (modoArrastre_ == 2) {
        a = std::min(arrastreIni_, texto_->line_start(pos));
        b = std::max(arrastreFin_, texto_->line_end(pos));
        if (b < texto_->length()) b++;
    } else {
        a = std::min(arrastreIni_, pos);
        b = std::max(arrastreIni_, pos);
    }
    if (a == b) texto_->unselect();
    else texto_->select(a, b);
    bool atras = pos < arrastreIni_;
    cursor_ = atras ? a : b;
    ancla_ = atras ? b : a;
    xPreferida_ = -1;
    redraw();
}

void AreaTexto::cb_autodesplazar(void* v) {
    AreaTexto* a = static_cast<AreaTexto*>(v);
    if (!a->arrastrando_) return;
    int dy = 0;
    if (a->ratonY_ < a->y()) dy = a->ratonY_ - a->y();
    else if (a->ratonY_ >= a->y() + a->h()) dy = a->ratonY_ - (a->y() + a->h()) + 1;
    if (!dy) return;
    a->desplazar(dy);
    int pos;
    a->posDeXY(a->ratonX_, a->ratonY_, pos);
    a->seleccionarArrastre(pos);
    Fl::repeat_timeout(0.05, cb_autodesplazar, v);
}

int AreaTexto::manejarRaton(int e) {
    int pos;
    switch (e) {
        case FL_PUSH: {
            if (Fl::focus() != this) take_focus();
            posDeXY(Fl::event_x(), Fl::event_y(), pos);
            if (Fl::event_button() == FL_MIDDLE_MOUSE) {
                moverCursor(pos, false);
                Fl::paste(*this, 0);
                return 1;
            }
            if (Fl::event_button() == FL_RIGHT_MOUSE) {
                int s0, s1;
                bool dentro = texto_->selection_position(&s0, &s1) && s0 != s1 && pos >= s0 && pos <= s1;
                if (!dentro) moverCursor(pos, false);
                if (alMenu) alMenu(Fl::event_x(), Fl::event_y());
                return 1;
            }
            int clics = Fl::event_clicks();
            if (Fl::event_state(FL_SHIFT)) {
                moverCursor(pos, true);
                modoArrastre_ = 0;
                arrastreIni_ = arrastreFin_ = ancla_;
            } else if (clics == 1) {
                modoArrastre_ = 1;
                arrastreIni_ = texto_->word_start(pos);
                arrastreFin_ = texto_->word_end(pos);
                int ci, cf;
                if (celdaEn(pos, ci, cf)) {   // la palabra no sale de la celda
                    arrastreIni_ = std::clamp(arrastreIni_, ci, cf);
                    arrastreFin_ = std::clamp(arrastreFin_, ci, cf);
                }
                seleccionarArrastre(pos);
            } else if (clics >= 2) {
                modoArrastre_ = 2;
                arrastreIni_ = texto_->line_start(pos);
                arrastreFin_ = texto_->line_end(pos);
                seleccionarArrastre(pos);
            } else {
                modoArrastre_ = 0;
                moverCursor(pos, false);
                arrastreIni_ = arrastreFin_ = pos;
            }
            arrastrando_ = true;
            ratonX_ = Fl::event_x();
            ratonY_ = Fl::event_y();
            return 1;
        }
        case FL_DRAG:
            if (!arrastrando_) return 0;
            ratonX_ = Fl::event_x();
            ratonY_ = Fl::event_y();
            posDeXY(ratonX_, ratonY_, pos);
            seleccionarArrastre(pos);
            if (ratonY_ < y() || ratonY_ >= y() + h()) {
                Fl::remove_timeout(cb_autodesplazar, this);
                Fl::add_timeout(0.05, cb_autodesplazar, this);
            }
            return 1;
        case FL_RELEASE: {
            arrastrando_ = false;
            Fl::remove_timeout(cb_autodesplazar, this);
            int s0, s1;
            if (texto_->selection_position(&s0, &s1) && s0 != s1) {
                char* t = texto_->selection_text();   // seleccion primaria (X11)
                std::string s = estilo::celdasComoTab(t);
                free(t);
                Fl::copy(s.c_str(), static_cast<int>(s.size()), 0);
            }
            return 1;
        }
    }
    return 0;
}

int AreaTexto::handle(int e) {
    if (!texto_) return Fl_Group::handle(e);
    switch (e) {
        case FL_FOCUS:
        case FL_UNFOCUS:
            redraw();
            return 1;
        case FL_KEYBOARD: {
            int r = manejarTecla();
            if (r && alMoverCursor) alMoverCursor();
            return r;
        }
        case FL_PASTE: {
            const char* t = Fl::event_text();
            if (!t) return 1;
            pegarTexto(t, Fl::event_length());
            if (alMoverCursor) alMoverCursor();
            return 1;
        }
        case FL_MOUSEWHEEL:
            if (Fl::event_state() & FL_CTRL) {
                if (alZoom && Fl::event_dy()) alZoom(Fl::event_dy() < 0 ? 1 : -1);
                return 1;
            }
            if (Fl::event_dy()) desplazar(Fl::event_dy() * 3 * metricas_[0].alto);
            return 1;
        case FL_PUSH:
            if (Fl::event_inside(barra_)) return Fl_Group::handle(e);
            [[fallthrough]];
        case FL_DRAG:
        case FL_RELEASE: {
            int r = manejarRaton(e);
            if (r && alMoverCursor) alMoverCursor();
            return r;
        }
        case FL_ENTER:
        case FL_MOVE:
            if (window()) window()->cursor(Fl::event_x() < x() + anchoUtil() ? FL_CURSOR_INSERT : FL_CURSOR_DEFAULT);
            Fl_Group::handle(e);
            return 1;
        case FL_LEAVE:
            if (window()) window()->cursor(FL_CURSOR_DEFAULT);
            return Fl_Group::handle(e);
    }
    return Fl_Group::handle(e);
}
