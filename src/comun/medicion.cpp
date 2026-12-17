#include "medicion.h"
#include <FL/Fl.H>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <unistd.h>

namespace {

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

double arranqueMs = 0;

void terminar(void*) {
    std::printf("arranque_ms=%.0f rss_kb=%ld\n", arranqueMs, rssMaximaKb());
    std::fflush(stdout);
    std::exit(0);
}

}  // namespace

void medirArranqueSiSePide() {
    if (!std::getenv("MI_OFIMATICA_MEDIR")) return;
    Fl::flush();                           // que la ventana realmente se dibuje
    while (Fl::wait(0) > 0) {}             // procesar los eventos pendientes (mapeo, expose)
    arranqueMs = msDesdeInicio();
    Fl::add_timeout(1.5, terminar);        // dejar que se asiente antes de leer la memoria
}
