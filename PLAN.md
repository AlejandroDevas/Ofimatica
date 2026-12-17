# Plan de acción: suite ofimática ligera para computadoras viejas

Fecha: 2026-12-16. Equipo de pruebas: `asus-c60`.

## 1. Para qué hardware construimos

Esto es lo que encontré al revisar `asus-c60` por SSH, junto con las especificaciones públicas del AMD C-60:

| Componente | Valor | Qué significa para el programa |
|---|---|---|
| CPU | AMD C-60 (Bobcat), 2 núcleos a 1.0 GHz (turbo 1.33 GHz en un núcleo), 9 W | Rendimiento por núcleo parecido a un Atom. Cada milisegundo cuenta: nada de recalcular todo en cada tecla. |
| Instrucciones | SSE2, SSSE3, SSE4a, POPCNT. **Sin SSE4.1/4.2 ni AVX** | Compilar con `-march=x86-64` (como hoy) o `-march=btver1`. Nunca usar `-march=native` en el equipo de desarrollo. |
| GPU | Radeon HD 6290 (80 shaders, ~276–400 MHz) | Sin OpenGL ni efectos. Dibujar solo lo visible. |
| RAM | Esta laptop tiene 7.3 GiB, pero estos equipos solían traer 2–4 GB de DDR3 de un solo canal | **Objetivo: que funcione bien con 2 GB** y otros programas abiertos. |
| Disco | HDD | Arranque en frío lento: pocas bibliotecas dinámicas y archivos chicos. |
| Pantalla | Netbooks de 10.1" a 1024×600, de 11.6"–14" a 1366×768 | La interfaz debe caber en **1024×600**. |
| Sistema | Arch Linux, X11 con LXQt/Openbox, FLTK 1.4.5, glibc 2.44, **sin g++** | Se compila en la máquina principal y se copia el binario (ver §4). |

### Presupuestos de rendimiento (metas medibles)

| Métrica | Meta por módulo |
|---|---|
| Arranque hasta ver la ventana (en frío, en la ASUS) | < 1 s (en caliente < 0.3 s) |
| Memoria residente (RSS) con un documento normal | < 30 MB |
| Latencia al escribir o moverse entre celdas | < 16 ms (un cuadro a 60 Hz) |
| Tamaño del binario | < 3 MB |

Línea base de hoy: cada binario ocupa unos **100 MB de RSS** (medido en la máquina de desarrollo, no en la ASUS). Casi todo debe venir de las bibliotecas de fuentes y de dibujo (Xft/fontconfig/pango, 52 bibliotecas enlazadas), no de nuestro código. Lo primero es medirlo en la ASUS (Fase 0).

## 2. Estado actual del proyecto

**Lo que ya está bien:**
- **C++ con FLTK es la elección correcta** para este hardware. Qt o GTK cargan decenas de MB solo para mostrar una ventana; Electron o la web quedan descartados. Hay que seguir con FLTK.
- Ya existe una separación en módulos: `comun/` (Documento, GestorArchivo), `texto/` y `calc/`.
- En la hoja de cálculo, el **modelo (`Hoja`) no depende de la interfaz**, así que se puede probar sin ventanas.
- El código es limpio: errores de fórmula (#DIV/0!, #REF!, #CICLO!), CSV con comillas, BOM de Excel y aviso de cambios sin guardar.

**Limitaciones y deuda técnica:**
1. **Texto**: es solo texto plano. No tiene buscar/reemplazar, deshacer en el menú, formato ni impresión.
2. **Hoja de cálculo**:
   - `Hoja::poner()` invalida **toda** la hoja en cada edición (`invalidar()`). Con 200×26 no se nota, pero no escala.
   - La cuadrícula es fija y densa: 200 filas × 26 columnas (A–Z). Una referencia como `AA1` da `#REF!`.
   - Solo hay 4 funciones (SUMA, PROMEDIO, MAX, MIN). Faltan comparaciones, SI, texto, `$A$1`, copiar/pegar y deshacer.
   - Solo guarda en CSV, así que se pierden el ancho de las columnas, los formatos y las varias hojas.
   - No acepta coma decimal (`3,5`), que es lo normal para usuarios en español.
3. **Repositorio**:
   - La refactorización a `comun/texto/calc` no está commiteada.
   - El commit anterior incluye archivos `.d`.
   - `.gitignore` no ignora `*.d` ni `mi_ofimatica_*`.
   - El `Makefile` tiene permisos de solo lectura.
4. No hay pruebas automáticas ni un script para mandar los binarios a la ASUS.
5. Faltan las presentaciones.

## 3. Decisiones de arquitectura

| Tema | Decisión | Por qué |
|---|---|---|
| Toolkit | FLTK 1.4, sin cambiar | Es el más liviano que sigue mantenido y ya está instalado. |
| Compilación | Seguir con Make; `comun/` pasa a ser una biblioteca estática `libcomun.a` | Es simple y suficiente. CMake solo si CLion lo pide. |
| Ejecutables | Un binario por módulo (texto, calc, presenta) más, al final, un lanzador | Cada uno carga solo lo que necesita y el arranque es más rápido. |
| Modelo y vista | Cada módulo tiene un modelo sin FLTK (`Hoja`, `DocTexto`, `Presentacion`) y una vista | Se puede probar sin pantalla y reutilizar al exportar. |
| **Formato propio** | **Subconjunto de ODF**: ODT, ODS y ODP (ZIP + XML) con **miniz + pugixml** incluidos en el repo | ODF es estándar y abierto, y LibreOffice lo abre en cualquier otra PC. miniz y pugixml son de un solo archivo, sin dependencias, y pesan unos 100 KB. |
| Formatos simples | TXT, CSV y Markdown siempre disponibles | Para intercambio rápido y como respaldo. |
| Office (DOCX/XLSX) | Más adelante, **solo importar**, con la misma pila miniz + pugixml | Es lo que más piden los usuarios, pero es caro de hacer bien. |
| Texto enriquecido | Primero `Fl_Text_Display` con *style buffer* (negrita, cursiva, títulos). Un widget propio de párrafos solo si se vuelve indispensable | Es el riesgo técnico más grande del proyecto. |
| Impresión/PDF | `Fl_Printer` y `Fl_PostScript_File_Device` de FLTK; PDF con `ps2pdf` si está instalado, o un escritor de PDF mínimo propio | Evita depender de cairo o poppler. |

## 4. Flujo de trabajo con la ASUS

La ASUS no tiene compilador, así que se compila en la máquina principal y se copia el binario. Las dos usan Arch con la misma glibc, así que los binarios son compatibles.

```bash
# scripts/desplegar.sh (por crear)
make -j$(nproc) && \
rsync -az mi_ofimatica_* asus-c60:~/Proyectos/Ofimatica/ && \
ssh asus-c60 'DISPLAY=:0 ~/Proyectos/Ofimatica/mi_ofimatica_calc'
```

```bash
# scripts/medir.sh (por crear): RSS y tiempo de arranque en la ASUS
ssh asus-c60 'cd ~/Proyectos/Ofimatica; for b in mi_ofimatica_*; do
  /usr/bin/time -f "$b %e s %M KB" env DISPLAY=:0 timeout 3 ./$b; done'
```

Cada fase termina con una corrida de `medir.sh` en la ASUS y una comparación contra los presupuestos de la §1.

## 5. Fases

### Fase 0: Cimientos (1–2 semanas)
- [x] Corregir `.gitignore` (`*.d`, `*.o`, `mi_ofimatica_*`) y quitar los `.d` del índice. Commitear la refactorización.
- [x] Convertir `comun/` en `libcomun.a`. Agregar `make test`.
- [x] Escribir pruebas unitarias sin GUI para `Hoja`: fórmulas, errores, ciclos y CSV de ida y vuelta. Con un `assert` casero basta; doctest es opcional.
- [x] Crear `scripts/desplegar.sh` y `scripts/medir.sh`.
- [x] **Medir en la ASUS** de dónde salen los ~100 MB: `pmap`, y probar una compilación de FLTK sin pango/Xft o con `-Os`. Anotar los resultados en `docs/rendimiento.md`.
- [x] Hacer que los programas abran el archivo pasado por la línea de comandos (`mi_ofimatica_texto archivo.txt`).

### Fase 1: Procesador de texto usable (3–4 semanas)
Primero un texto plano sólido:
- [x] Deshacer y rehacer en el menú (`Fl_Text_Buffer::undo/redo`), copiar, cortar y pegar.
- [x] Buscar y reemplazar, e ir a una línea.
- [x] Ajuste de línea (*word wrap*), elegir fuente y tamaño, y zoom con Ctrl + rueda.
- [x] Barra de estado con línea, columna y conteo de palabras.
- [x] **Autoguardado y recuperación** en `~/.local/share/mi_ofimatica/`, porque las baterías viejas se apagan sin aviso.
- [x] Archivos recientes y configuración en `~/.config/mi_ofimatica/config.ini`.

Después, texto con formato:
- [x] Estilos por carácter (negrita, cursiva, subrayado) y por párrafo (Título 1–3, normal, lista) usando el *style buffer*.
- [x] Guardar y abrir **ODT** (subconjunto) y Markdown.
- [x] Imprimir y exportar a PDF.

### Fase 2: Hoja de cálculo seria (4–6 semanas)
Rendimiento:
- [x] **Recálculo incremental**: un grafo de dependencias que recalcule solo las celdas que dependen de la editada.
- [x] Almacenamiento disperso (`unordered_map` o bloques), columnas AA… y una hoja de al menos 10 000 × 100. Usar un parser sin excepciones para errores comunes, porque las excepciones de C++ son lentas en Bobcat.

Funciones:
- [x] Operadores `^ & = <> < > <= >=`; funciones SI/IF, Y, O, CONTAR, CONTARA, REDONDEAR, ABS, HOY y CONCATENAR.
- [x] Referencias absolutas y relativas (`$A$1`), copiar/pegar y rellenar arrastrando que ajuste las referencias.
- [x] Deshacer y rehacer, y seleccionar rangos con Shift + flechas o arrastrando el ratón.
- [x] Formato de celda (decimales, %, moneda, alineación, negrita) y ancho de columna persistente.
- [x] Configuración regional: coma decimal y `;` como separador de argumentos y de CSV.
- [x] Varias hojas (pestañas) y ordenar por columna.
- [x] Guardar y abrir **ODS**; CSV sigue disponible.
- [x] Prueba de rendimiento: 10 000 filas con fórmulas en cadena deben recalcular en menos de 100 ms en la ASUS.

### Fase 3: Presentaciones (4–5 semanas)
- [x] Modelo `Presentacion`: lista de diapositivas, cada una con cuadros de texto e imágenes.
- [x] Plantillas fijas: título; título y viñetas; título e imagen; dos columnas. Sin animaciones.
- [x] Editor con miniaturas a la izquierda y la diapositiva al centro, que quepa en 1024×600.
- [x] Modo presentación a pantalla completa (flechas, espacio, Esc) con un fondo pre-renderizado.
- [x] Imágenes PNG/JPEG con `Fl_PNG_Image`/`Fl_JPEG_Image`, **reducidas al tamaño de la pantalla al insertarlas**: una foto de 12 MP ocupa unos 48 MB en RAM.
- [x] Guardar y abrir **ODP** (subconjunto) y exportar a PDF.

### Fase 4: Integración y distribución (2–3 semanas)
- [x] Lanzador `mi_ofimatica` con pantalla de inicio (Nuevo documento / hoja / presentación, y recientes).
- [x] Estilo visual común: tema FLTK `gtk+` o `gleam`, iconos y atajos coherentes entre módulos.
- [x] Archivos `.desktop`, tipos MIME e iconos para abrir los archivos con doble clic en PCManFM-Qt.
- [x] Empaquetado: un `PKGBUILD` para Arch y, para otras distros, un binario con FLTK estático compilado en una distro con glibc más vieja (Debian estable).
- [x] Manual corto de usuario.

### Fase 5: Extras opcionales (según demanda)
- [x] Importar DOCX (hecho en la Fase 1b) e importar XLSX (hojas, fórmulas también compartidas, formatos y anchos).
- [x] Gráficos simples (barras, líneas, pastel) en la hoja de cálculo, que se guardan como PNG o PDF.
- [x] Corrector ortográfico con Hunspell, opcional porque los diccionarios ocupan 5–20 MB (hecho en la Fase 1b).
- [x] Insertar una tabla de la hoja de cálculo en el texto: al pegarla, las columnas quedan alineadas con tabuladores.

## 6. Reglas de rendimiento para todo el código
1. Dibujar solo lo visible. `Fl_Table` ya lo hace; hay que mantenerlo así en el texto y en las presentaciones.
2. Nada de trabajo O(documento) por cada tecla: ni recálculo total, ni copiar todo el buffer, ni `buffer_->text()` en cada cambio.
3. Cargar todo de forma diferida: diálogos, imágenes y diccionarios solo cuando se usan.
4. Escribir el autoguardado en un hilo aparte o con `Fl::add_timeout`, nunca bloqueando la interfaz. Hay 2 núcleos, así que se puede usar el segundo.
5. Medir antes de optimizar: `perf` o `valgrind --tool=massif` en la máquina de desarrollo, y `medir.sh` en la ASUS.
6. Poner un límite de memoria en las pruebas: correr con `ulimit -v` cerca de 300 MB para simular un equipo con 2 GB.

## 7. Riesgos

| Riesgo | Mitigación |
|---|---|
| El texto enriquecido con `Fl_Text_Display` se queda corto (sin tamaños de fuente variables por tramo, sin tablas) | Limitar el alcance a estilos básicos. El widget propio de párrafos va como proyecto aparte y solo si hace falta. |
| La compatibilidad con ODF/Office consume todo el tiempo | Soportar un subconjunto documentado y probar contra archivos de LibreOffice en cada versión. |
| El consumo de RAM base (fuentes) no baja | Investigarlo en la Fase 0. Si hace falta, compilar FLTK sin pango y con Xft simple. |
| Probar solo en una laptop | Conseguir un segundo equipo viejo, o una VM con 1 núcleo, 1 GB y CPU limitada (`-cpu` de QEMU sin SSE4.1). |

## 8. Orden recomendado
Fase 0 → Fase 1 (texto plano sólido) → Fase 2 (rendimiento y funciones de la hoja) → Fase 1 (texto con formato y ODT) → Fase 3 → Fase 4. La idea es dejar primero dos módulos **realmente usables** con formatos simples, y después invertir en formatos estándar y en presentaciones.

## Fuentes
- [Notebookcheck: AMD C-60](https://www.notebookcheck.net/AMD-C-60-Notebook-Processor.51806.0.html)
- [Notebookcheck: Radeon HD 6290](https://www.notebookcheck.net/AMD-Radeon-HD-6290.51810.0.html)
- [TechPowerUp CPU DB: C-60](https://www.techpowerup.com/cpudb/796/c-60)
- [Wikipedia: AMD Bobcat](https://www.wikipedia.com/wiki/AMD_Bobcat)
- [OpenXLSX (pugixml + miniz)](https://github.com/gvollant/OpenXLSX) y [xlnt](https://github.com/MoffD/xlnt): referencia de cómo leer formatos ZIP+XML con esa pila
