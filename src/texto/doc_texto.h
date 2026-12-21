#ifndef DOC_TEXTO_H
#define DOC_TEXTO_H

#include <string>
#include <vector>

// Modelo del documento de texto, sin FLTK.
//
// El texto va en UTF-8 y cada byte tiene un byte de estilo en paralelo (la vista,
// AreaTexto, lee los dos Fl_Text_Buffer tal cual). Cada linea es un parrafo; las
// que empiezan con "• " o "1. " son elementos de lista.
//
// El formato de un parrafo (alineacion, interlineado y sangria) va en el byte de
// estilo de su salto de linea; asi viaja con el texto al cortar, pegar y deshacer.
// El ultimo parrafo no tiene salto: su formato va aparte (formatoFinal).
//
// Un byte de estilo de texto es 'A' + indice, con
//   indice = parrafo * 12 + linea * 4 + (negrita | cursiva << 1)
//   linea:  0 nada, 1 subrayado, 2 error de ortografia (solo para dibujar)
// Un salto de linea lleva el tipo de parrafo y el formato (0..47). Con formato
// 0..3 (solo alineacion) el codigo es el de texto con la alineacion en los bits de
// negrita y cursiva; los demas usan los bytes 128..255 y 16..63, que el texto no
// usa (ver codigoSalto).
namespace estilo {

enum Bits { NEGRITA = 1, CURSIVA = 2, SUBRAYADO = 4 };
enum Parrafo { NORMAL = 0, TITULO1, TITULO2, TITULO3, CANT_PARRAFOS };
const int CANT_ESTILOS = CANT_PARRAFOS * 12;

char codigo(int parrafo, int bits, bool ortografia = false);
int parrafo(char c);
int bits(char c);            // NEGRITA | CURSIVA | SUBRAYADO
bool ortografia(char c);
char conParrafo(char c, int parrafo);
char conBits(char c, int bits);
char conOrtografia(char c, bool error);

enum Alineacion { IZQUIERDA = 0, CENTRO, DERECHA, JUSTIFICADO };
enum Interlineado { SENCILLO = 0, UNO_Y_MEDIO, DOBLE, CANT_INTERLINEADOS };
// Sangria: la primera linea entra 1,25 cm, o todo el parrafo entra 1,25 o 2,5 cm.
enum Sangria { SIN_SANGRIA = 0, PRIMERA_LINEA, IZQUIERDA_1, IZQUIERDA_2, CANT_SANGRIAS };
const double CM_SANGRIA = 1.25;

// Formato de parrafo: alineacion + 4 * (interlineado + 3 * sangria), de 0 a 47.
const int CANT_FORMATOS = 4 * CANT_INTERLINEADOS * CANT_SANGRIAS;
inline int formatoCon(int alin, int interlineado, int sangria) { return alin + 4 * (interlineado + CANT_INTERLINEADOS * sangria); }
inline int alineacionDe(int f) { return f & 3; }
inline int interlineadoDe(int f) { return (f / 4) % CANT_INTERLINEADOS; }
inline int sangriaDe(int f) { return (f / 4) / CANT_INTERLINEADOS; }
double factorInterlineado(int interlineado);   // 1, 1.5 o 2
int sangriaEnNiveles(int sangria);              // cuantas veces CM_SANGRIA entra todo el parrafo

char codigoSalto(int parrafo, int formato);   // byte de estilo de un salto de linea
int formato(char saltoDeLinea);
char conFormato(char saltoDeLinea, int formato);
int alineacion(char saltoDeLinea);
char conAlineacion(char saltoDeLinea, int a);
// Codigo de texto que se usa para dibujar o medir (un salto da el de su tipo de parrafo).
int indiceVista(char c);

// Formato de parrafo tal como viene en un ODT o un DOCX: cada dato puede faltar
// (y entonces se hereda del estilo padre). Las medidas van en centimetros.
struct FormatoLeido {
    int alineacion = -1;
    double interlineado = -1;   // 1 sencillo, 1.15, 1.5, 2...
    double margen = -1e9;       // margen izquierdo
    double primera = -1e9;      // sangria de la primera linea (negativa: francesa)
    void heredar(const FormatoLeido& hijo);   // lo que tiene el hijo gana
    int formato(bool lista) const;            // el mas parecido (en las listas no hay sangria)
};
double cmDeLargo(const std::string& v);   // "1.25cm", "0.5in", "12.7mm", "36pt"; -1e9 si no se entiende

extern const char* const VINETA;   // "• "
const int LARGO_VINETA = 4;        // bytes de "• " en UTF-8

// Elementos de lista: el parrafo empieza con "• " (viñeta) o con un numero de 1 a
// 3 cifras, punto y espacio ("1. ", "12. "), como en Markdown. Devuelve los bytes
// del prefijo (0 si no es lista) y en *numero el numero (0 si es viñeta).
size_t prefijoLista(const std::string& texto, size_t inicio, int* numero = nullptr);
std::string prefijoNumero(int n);   // "n. "

// Tablas: cada fila es un parrafo con las celdas separadas por CELDA, un byte de
// control que el texto escrito nunca tiene (al copiar y en el texto plano pasa a
// ser un tabulador). Una fila tiene al menos dos celdas; las filas seguidas forman
// una tabla. Asi deshacer, buscar, la ortografia y el corte de lineas siguen
// trabajando sobre el texto de siempre.
const char CELDA = '\x1f';
bool esFila(const std::string& texto, size_t inicio, size_t fin);
int cantidadCeldas(const std::string& texto, size_t inicio, size_t fin);   // 1 si no es fila
std::string sinCeldas(std::string s);      // CELDA -> espacio (texto que viene de afuera)
std::string celdasComoTab(std::string s);  // CELDA -> tabulador (copiar, texto plano)
std::string tablaVacia(int filas, int columnas);   // filas separadas por '\n', sin salto final

}  // namespace estilo

struct DocTexto {
    std::string texto;
    std::string estilos;   // mismo largo que texto
    bool numerosPagina = true;   // numero de pagina al pie al imprimir (y en el ODT)
    int formatoFinal = 0;        // formato del ultimo parrafo (no tiene salto de linea)

    void ponerTextoPlano(const std::string& t);   // todo con estilo normal

    // Recorrido por parrafos: [inicio, fin) sin el salto de linea.
    // lista: es elemento de lista (viñeta o numerada); numero > 0 si es numerada;
    // prefijo: bytes de "• " o "12. " al principio.
    // formato: alineacion, interlineado y sangria (estilo::formatoCon); alineacion: la de formato.
    // fila: es una fila de tabla (ver estilo::CELDA); nunca es lista.
    struct Parrafo { size_t inicio, fin; int tipo; bool lista; int numero = 0; size_t prefijo = 0; int alineacion = 0; int formato = 0; bool fila = false; };
    std::vector<Parrafo> parrafos() const;

    // Tramos de un parrafo con los mismos bits de caracter.
    struct Tramo { size_t inicio, fin; int bits; };
    std::vector<Tramo> tramos(size_t inicio, size_t fin) const;

    // Agrega texto al final con un estilo. Los saltos de linea no llevan bits: cierran
    // el ultimo parrafo con su formato (formatoFinal), que sigue valiendo para el
    // parrafo nuevo hasta que se cambie.
    // Si t trae el separador de celdas (estilo::CELDA), se cambia por un espacio:
    // las celdas se agregan con agregarCelda.
    void agregar(const std::string& t, int parrafo, int bits);
    void agregarCelda();   // termina una celda de la fila que se esta armando

    // Forma canonica: todo el parrafo (incluido su salto de linea final) tiene el
    // tipo de parrafo de su primer caracter, y los saltos de linea solo llevan el
    // formato de parrafo.
    void normalizar();
};

// Una tabla copiada de una hoja de calculo (texto separado por tabuladores, dos o
// mas filas con la misma cantidad de columnas, dos o mas) convertida en filas de
// tabla: celdas separadas por estilo::CELDA y filas por '\n', sin salto al final.
// Si el texto no es una tabla, devuelve false y no toca "filas".
bool tablaDeTsv(const std::string& tsv, std::string& filas);

#endif
