#ifndef MEDICION_H
#define MEDICION_H

// Si la variable de entorno MI_OFIMATICA_MEDIR esta definida, el programa
// imprime cuanto tardo desde que el sistema lo lanzo hasta mostrar su ventana
// y su memoria maxima (RSS), y se cierra solo. Lo usa scripts/medir.sh.
//
// Si MI_OFIMATICA_CAPTURA=archivo.png esta definida, guarda una captura de la
// ventana principal en ese archivo y se cierra (para revisar la interfaz sin
// estar frente a la pantalla). MI_OFIMATICA_ESPERA=segundos (por defecto 1.5).
//
// Si MI_OFIMATICA_TECLAS esta definida, antes de la captura se "escribe" ese
// guion como si fuera el usuario. Texto normal se teclea tal cual; entre llaves
// van teclas especiales y clics:
//   {Return} {Tab} {BackSpace} {Delete} {Escape} {Left} {Right} {Up} {Down}
//   {Home} {End} {PageUp} {PageDown} {F2} {F3}   con prefijos ctrl+ shift+ alt+
//   {ctrl+b}  {shift+Right}  {clic:120,80}  {dobleclic:120,80}  {clicderecho:120,80}  {arrastre:10,10,90,10}
//   {pausa}   (deja que se procesen los eventos pendientes)
//
// Llamar justo despues de mostrar la ventana principal.
void medirArranqueSiSePide();

// Milisegundos desde que el sistema lanzo el proceso (para medir partes del arranque).
double msDesdeInicio();

#endif
