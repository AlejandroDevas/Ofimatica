#include "plataforma.h"
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#include <shellapi.h>
#else
#include <dirent.h>
#include <dlfcn.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <climits>
#endif

namespace plataforma {

#ifdef _WIN32
namespace {
std::wstring ancho(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring r(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &r[0], n);
    return r;
}
std::string utf8(const std::wstring& s) {
    if (s.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string r(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &r[0], n, nullptr, nullptr);
    return r;
}
// Un argumento para la linea de comandos de Windows (comillas y barras como CommandLineToArgvW).
std::wstring citar(const std::wstring& a) {
    if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
    std::wstring r = L"\"";
    size_t barras = 0;
    for (wchar_t c : a) {
        if (c == L'\\') { barras++; continue; }
        if (c == L'"') r.append(barras * 2 + 1, L'\\');
        else r.append(barras, L'\\');
        barras = 0;
        r += c;
    }
    r.append(barras * 2, L'\\');
    return r + L"\"";
}
}  // namespace
#endif

bool esSeparador(char c) {
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

void tiempoLocal(std::time_t t, std::tm& r) {
#ifdef _WIN32
    localtime_s(&r, &t);
#else
    localtime_r(&t, &r);
#endif
}

void tiempoUtc(std::time_t t, std::tm& r) {
#ifdef _WIN32
    gmtime_s(&r, &t);
#else
    gmtime_r(&t, &r);
#endif
}

std::time_t desdeUtc(std::tm& t) {
#ifdef _WIN32
    return _mkgmtime(&t);
#else
    return timegm(&t);
#endif
}

int pid() {
#ifdef _WIN32
    return static_cast<int>(GetCurrentProcessId());
#else
    return static_cast<int>(getpid());
#endif
}

bool procesoVivo(int p) {
    if (p <= 0) return false;
#ifdef _WIN32
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(p));
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    DWORD codigo = 0;
    bool vivo = GetExitCodeProcess(h, &codigo) && codigo == STILL_ACTIVE;
    CloseHandle(h);
    return vivo;
#else
    return kill(p, 0) == 0 || errno == EPERM;
#endif
}

std::string rutaEjecutable() {
#ifdef _WIN32
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
    return n ? utf8(std::wstring(buf, n)) : std::string();
#else
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    if (n <= 0) return std::string();
    return std::string(buf, static_cast<size_t>(n));
#endif
}

bool reemplazarPor(const std::string& programa, const std::vector<std::string>& args) {
#ifdef _WIN32
    std::wstring linea = citar(ancho(programa));
    for (size_t i = 1; i < args.size(); i++) linea += L" " + citar(ancho(args[i]));
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    std::memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    std::wstring exe = ancho(programa);
    if (!CreateProcessW(exe.c_str(), &linea[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    std::exit(0);
#else
    std::vector<char*> v;
    for (const std::string& a : args) v.push_back(const_cast<char*>(a.c_str()));
    v.push_back(nullptr);
    if (programa.find('/') != std::string::npos) execv(programa.c_str(), v.data());
    else execvp(programa.c_str(), v.data());
    return false;
#endif
}

bool lanzar(const std::string& programa, const std::vector<std::string>& args) {
#ifdef _WIN32
    std::wstring linea = citar(ancho(programa));
    for (size_t i = 1; i < args.size(); i++) linea += L" " + citar(ancho(args[i]));
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    std::memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    std::wstring exe = ancho(programa);
    if (!CreateProcessW(exe.c_str(), &linea[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#else
    // Doble fork: el nieto queda a cargo de init y no deja un proceso zombi.
    pid_t p = fork();
    if (p < 0) return false;
    if (p == 0) {
        if (fork() != 0) _exit(0);
        setsid();
        std::vector<char*> v;
        for (const std::string& a : args) v.push_back(const_cast<char*>(a.c_str()));
        v.push_back(nullptr);
        if (programa.find('/') != std::string::npos) execv(programa.c_str(), v.data());
        else execvp(programa.c_str(), v.data());
        _exit(127);
    }
    int estado = 0;
    waitpid(p, &estado, 0);
    return WIFEXITED(estado) && WEXITSTATUS(estado) == 0;
#endif
}

void argumentosUtf8(int& argc, char**& argv) {
#ifdef _WIN32
    int n = 0;
    LPWSTR* w = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!w) return;
    static std::vector<std::string> guardados;
    static std::vector<char*> punteros;
    guardados.clear();
    for (int i = 0; i < n; i++) guardados.push_back(utf8(w[i]));
    LocalFree(w);
    punteros.clear();
    for (std::string& s : guardados) punteros.push_back(&s[0]);
    punteros.push_back(nullptr);
    argc = n;
    argv = punteros.data();
#else
    (void)argc;
    (void)argv;
#endif
}

void* abrirBiblioteca(const char* nombre) {
#ifdef _WIN32
    return reinterpret_cast<void*>(LoadLibraryW(ancho(nombre).c_str()));
#else
    return dlopen(nombre, RTLD_NOW | RTLD_LOCAL);
#endif
}

void* simbolo(void* b, const char* nombre) {
#ifdef _WIN32
    return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(b), nombre));
#else
    return dlsym(b, nombre);
#endif
}

void cerrarBiblioteca(void* b) {
    if (!b) return;
#ifdef _WIN32
    FreeLibrary(reinterpret_cast<HMODULE>(b));
#else
    dlclose(b);
#endif
}

std::vector<std::string> listar(const std::string& dir) {
    std::vector<std::string> r;
#ifdef _WIN32
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW(ancho(dir + "\\*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        std::string n = utf8(d.cFileName);
        if (n != "." && n != "..") r.push_back(n);
    } while (FindNextFileW(h, &d));
    FindClose(h);
#else
    DIR* d = opendir(dir.c_str());
    if (!d) return r;
    while (dirent* e = readdir(d)) {
        std::string n = e->d_name;
        if (n != "." && n != "..") r.push_back(n);
    }
    closedir(d);
#endif
    return r;
}

std::string dirTemporal() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH + 1];
    DWORD n = GetTempPathW(MAX_PATH + 1, buf);
    std::string r = n ? utf8(std::wstring(buf, n)) : std::string("C:\\Windows\\Temp\\");
    while (r.size() > 3 && esSeparador(r.back())) r.pop_back();
    return r;
#else
    const char* t = std::getenv("TMPDIR");
    return t && *t ? t : "/tmp";
#endif
}

std::string crearDirTemporal(const std::string& prefijo) {
#ifdef _WIN32
    for (int i = 0; i < 1000; i++) {
        std::string d = dirTemporal() + "\\" + prefijo + std::to_string(pid()) + "_" +
                        std::to_string(GetTickCount() + static_cast<DWORD>(i));
        if (CreateDirectoryW(ancho(d).c_str(), nullptr)) return d;
    }
    return dirTemporal();
#else
    std::string plantilla = dirTemporal() + "/" + prefijo + "XXXXXX";
    std::vector<char> b(plantilla.begin(), plantilla.end());
    b.push_back(0);
    const char* d = mkdtemp(b.data());
    return d ? d : dirTemporal();
#endif
}

std::string dirActual() {
#ifdef _WIN32
    wchar_t buf[32768];
    DWORD n = GetCurrentDirectoryW(32768, buf);
    return n ? utf8(std::wstring(buf, n)) : std::string(".");
#else
    char buf[PATH_MAX];
    return getcwd(buf, sizeof buf) ? std::string(buf) : std::string(".");
#endif
}

std::string variable(const char* nombre) {
#ifdef _WIN32
    const wchar_t* v = _wgetenv(ancho(nombre).c_str());
    return v ? utf8(v) : std::string();
#else
    const char* v = std::getenv(nombre);
    return v ? v : std::string();
#endif
}

std::FILE* abrir(const std::string& ruta, const char* modo) {
#ifdef _WIN32
    return _wfopen(ancho(ruta).c_str(), ancho(modo).c_str());
#else
    return std::fopen(ruta.c_str(), modo);
#endif
}

bool sincronizar(std::FILE* f) {
#ifdef _WIN32
    return _commit(_fileno(f)) == 0;
#else
    return fsync(fileno(f)) == 0;
#endif
}

bool reemplazar(const std::string& de, const std::string& a) {
#ifdef _WIN32
    return MoveFileExW(ancho(de).c_str(), ancho(a).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return std::rename(de.c_str(), a.c_str()) == 0;
#endif
}

bool borrar(const std::string& ruta) {
#ifdef _WIN32
    return _wremove(ancho(ruta).c_str()) == 0;
#else
    return std::remove(ruta.c_str()) == 0;
#endif
}

bool crearDirectorio(const std::string& ruta) {
#ifdef _WIN32
    if (_wmkdir(ancho(ruta).c_str()) == 0) return true;
#else
    if (mkdir(ruta.c_str(), 0755) == 0) return true;
#endif
    return errno == EEXIST;
}

bool info(const std::string& ruta, long long* tamano) {
#ifdef _WIN32
    struct _stat64 st;
    if (_wstat64(ancho(ruta).c_str(), &st) != 0) return false;
#else
    struct stat st;
    if (stat(ruta.c_str(), &st) != 0) return false;
#endif
    if (tamano) *tamano = static_cast<long long>(st.st_size);
    return true;
}

}  // namespace plataforma
