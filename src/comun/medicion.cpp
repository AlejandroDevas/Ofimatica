#include <cctype>
#include "medicion.h"
#include <FL/Fl.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/Fl_Window.H>
#include <FL/fl_draw.H>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <ctime>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <unistd.h>
#endif

#ifdef _WIN32
// Milisegundos desde que se creo el proceso.
double msDesdeInicio() {
    FILETIME creado, salida, kernel, usuario, ahora;
    if (!GetProcessTimes(GetCurrentProcess(), &creado, &salida, &kernel, &usuario)) return -1;
    GetSystemTimeAsFileTime(&ahora);
    auto n = [](const FILETIME& f) { return (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return (n(ahora) - n(creado)) / 10000.0;   // unidades de 100 ns
}

namespace {

long rssMaximaKb() {
    PROCESS_MEMORY_COUNTERS m;
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m)) return -1;
    return static_cast<long>(m.PeakWorkingSetSize / 1024);
}
#else
// Milisegundos desde que arranco el proceso (campo 22 de /proc/self/stat).
double msDesdeInicio() {
    FILE* f = std::fopen("/proc/self/stat", "r");
    if (!f) return -1;
    char buf[1024];
    size_t n = std::fread(buf, 1, sizeof buf - 1, f);
    std::fclose(f);
    buf[n] = 0;
    const char* p = std::strrchr(buf, ')');   // el nombre del proceso puede tener espacios
    if (!p) return -1;
    unsigned long long inicio = 0;
    int campo = 2;
    for (const char* q = p + 1; *q; q++) {
        if (*q == ' ') {
            campo++;
            if (campo == 22) { inicio = std::strtoull(q + 1, nullptr, 10); break; }
        }
    }
    timespec ahora;
    clock_gettime(CLOCK_BOOTTIME, &ahora);
    double ahoraMs = ahora.tv_sec * 1000.0 + ahora.tv_nsec / 1e6;
    return ahoraMs - inicio * 1000.0 / sysconf(_SC_CLK_TCK);
}

namespace {

long rssMaximaKb() {
    FILE* f = std::fopen("/proc/self/status", "r");
    if (!f) return -1;
    char linea[256];
    long kb = -1;
    while (std::fgets(linea, sizeof linea, f))
        if (std::strncmp(linea, "VmHWM:", 6) == 0) kb = std::atol(linea + 6);
    std::fclose(f);
    return kb;
}

#endif

double arranqueMs = 0;

Fl_Window* ventanaPrincipal() {
    Fl_Window* w = Fl::first_window();
    while (w && w->modal()) w = Fl::next_window(w);
    return w;
}

void procesar() {
    Fl::flush();
    for (int i = 0; i < 20 && Fl::wait(0.01) > 0; i++) {}
}

void tecla(int keysym, int estado, const std::string& texto) {
    static char buf[16];
    std::snprintf(buf, sizeof buf, "%s", texto.c_str());
    Fl::e_keysym = keysym;
    Fl::e_original_keysym = keysym;
    Fl::e_state = estado;
    Fl::e_text = buf;
    Fl::e_length = static_cast<int>(std::strlen(buf));
    Fl_Window* destino = Fl::modal() ? Fl::modal() : (Fl::focus() ? Fl::focus()->window() : ventanaPrincipal());
    if (destino) Fl::handle(FL_KEYDOWN, destino);
    Fl::e_state = 0;
    procesar();
}

void raton(int evento, int x, int y, int clics, int boton = 1) {
    Fl_Window* w = Fl::modal() ? Fl::modal() : ventanaPrincipal();
    if (!w) return;
    Fl::e_x = x; Fl::e_y = y;
    Fl::e_x_root = w->x() + x; Fl::e_y_root = w->y() + y;
    Fl::e_keysym = FL_Button + boton;
    Fl::e_state = (evento == FL_RELEASE) ? 0 : FL_BUTTON(boton);
    Fl::e_clicks = clics;
    Fl::e_is_click = 1;
    Fl::handle(evento, w);
}

void clic(int x, int y, int clics, int boton = 1) {
    raton(FL_MOVE, x, y, 0);
    raton(FL_PUSH, x, y, clics, boton);
    raton(FL_RELEASE, x, y, clics, boton);
    procesar();
}

int teclaPorNombre(const std::string& n) {
    struct { const char* nombre; int keysym; } tabla[] = {
        {"Return", FL_Enter}, {"Tab", FL_Tab}, {"BackSpace", FL_BackSpace}, {"Delete", FL_Delete},
        {"Escape", FL_Escape}, {"Left", FL_Left}, {"Right", FL_Right}, {"Up", FL_Up}, {"Down", FL_Down},
        {"Home", FL_Home}, {"End", FL_End}, {"PageUp", FL_Page_Up}, {"PageDown", FL_Page_Down},
        {"space", ' '},
    };
    for (auto& t : tabla) if (n == t.nombre) return t.keysym;
    if (n.size() >= 2 && n[0] == 'F' && std::isdigit(static_cast<unsigned char>(n[1]))) return FL_F + std::atoi(n.c_str() + 1);
    if (n.size() == 1) return static_cast<unsigned char>(n[0]);
    return 0;
}

// El guion avanza de a una orden por temporizador: asi sigue funcionando aunque
// una orden abra un dialogo modal con su propio ciclo de eventos.
std::string guion;
size_t posGuion = 0;

void ejecutarOrden(std::string orden) {
    int x, y, x2, y2;
    if (std::sscanf(orden.c_str(), "clic:%d,%d", &x, &y) == 2) { clic(x, y, 0); return; }
    if (std::sscanf(orden.c_str(), "dobleclic:%d,%d", &x, &y) == 2) { clic(x, y, 0); clic(x, y, 1); return; }
    if (std::sscanf(orden.c_str(), "clicderecho:%d,%d", &x, &y) == 2) { clic(x, y, 0, 3); return; }
    if (std::sscanf(orden.c_str(), "arrastre:%d,%d,%d,%d", &x, &y, &x2, &y2) == 4) {
        raton(FL_MOVE, x, y, 0);
        raton(FL_PUSH, x, y, 0);
        for (int k = 1; k <= 5; k++) raton(FL_DRAG, x + (x2 - x) * k / 5, y + (y2 - y) * k / 5, 0);
        raton(FL_RELEASE, x2, y2, 0);
        procesar();
        return;
    }
    if (orden == "pausa") { procesar(); return; }
    int estado = 0;
    for (;;) {
        if (orden.compare(0, 5, "ctrl+") == 0) { estado |= FL_CTRL; orden = orden.substr(5); }
        else if (orden.compare(0, 6, "shift+") == 0) { estado |= FL_SHIFT; orden = orden.substr(6); }
        else if (orden.compare(0, 4, "alt+") == 0) { estado |= FL_ALT; orden = orden.substr(4); }
        else break;
    }
    int k = teclaPorNombre(orden);
    std::string texto;
    if (k == FL_Enter) texto = "\r";
    else if (k == FL_Tab) texto = "\t";
    else if (k == FL_BackSpace) texto = "\b";
    // con Alt el texto es la letra, como en X11 (los atajos «&Cambiar» la buscan ahi)
    else if (k < 128 && !(estado & FL_CTRL)) texto = std::string(1, static_cast<char>(k));
    else if (k < 128 && (estado & FL_CTRL)) texto = std::string(1, static_cast<char>(k & 0x1f));
    if (k) tecla(k, estado, texto);
}

void capturar(void*);

void pasoGuion(void*) {
    if (posGuion >= guion.size()) { Fl::add_timeout(0.8, capturar); return; }
    // el siguiente paso se programa antes: la orden puede abrir un dialogo modal
    // que no vuelve hasta cerrarse, y el guion tiene que poder seguir tecleando en el
    Fl::add_timeout(0.03, pasoGuion);
    const std::string& g = guion;
    size_t i = posGuion;
    if (g[i] != '{') {
        size_t largo = 1;   // un caracter UTF-8 completo
        unsigned char c = static_cast<unsigned char>(g[i]);
        if (c >= 0xF0) largo = 4; else if (c >= 0xE0) largo = 3; else if (c >= 0xC0) largo = 2;
        posGuion += largo;
        tecla(largo == 1 ? c : 0xffff, 0, g.substr(i, largo));
    } else {
        size_t fin = g.find('}', i);
        if (fin == std::string::npos) fin = g.size();
        posGuion = fin + 1;
        ejecutarOrden(g.substr(i + 1, fin - i - 1));
    }
}

void capturar(void*) {
    const char* ruta = std::getenv("MI_OFIMATICA_CAPTURA");
    Fl_Window* w = ventanaPrincipal();
    if (w) {
        w->make_current();
        Fl_RGB_Image* img = fl_capture_window(w, 0, 0, w->w(), w->h());
        if (img) {
            fl_write_png(ruta, img);
            delete img;
        }
    }
    // Tambien los dialogos abiertos (por ejemplo, un aviso al abrir un archivo).
    int n = 0;
    for (Fl_Window* d = Fl::first_window(); d; d = Fl::next_window(d)) {
        if (d == w) continue;
        d->make_current();
        Fl_RGB_Image* img = fl_capture_window(d, 0, 0, d->w(), d->h());
        if (img) {
            std::string r = std::string(ruta) + ".dialogo" + std::to_string(++n) + ".png";
            fl_write_png(r.c_str(), img);
            delete img;
        }
    }
    std::exit(0);
}

void terminar(void*) {
    std::printf("arranque_ms=%.0f rss_kb=%ld\n", arranqueMs, rssMaximaKb());
    std::fflush(stdout);
    std::exit(0);
}

}  // namespace

void medirArranqueSiSePide() {
    if (std::getenv("MI_OFIMATICA_CAPTURA")) {
        const char* e = std::getenv("MI_OFIMATICA_ESPERA");
        if (const char* g = std::getenv("MI_OFIMATICA_TECLAS")) guion = g;
        Fl::add_timeout(e ? std::atof(e) : 1.5, pasoGuion);
    }
    if (!std::getenv("MI_OFIMATICA_MEDIR")) return;
    // Hasta que la ventana este de verdad en pantalla y dibujada: sin esperar el
    // "expose", el dibujo (y la carga de fuentes, ~70 ms en la ASUS) quedaba
    // fuera de la medicion y los numeros salian mas bajos de lo real.
    if (Fl_Window* w = Fl::first_window()) w->wait_for_expose();
    Fl::flush();
    while (Fl::wait(0) > 0) {}
    Fl::flush();
    arranqueMs = msDesdeInicio();
    Fl::add_timeout(1.5, terminar);        // dejar que se asiente antes de leer la memoria
}
