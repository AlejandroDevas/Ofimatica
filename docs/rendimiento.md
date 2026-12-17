# Rendimiento medido

Todas las mediciones son en `asus-c60` (AMD C-60, 2×1.0 GHz, Arch + LXQt sobre X11),
con `scripts/medir.sh`. El arranque se cuenta desde que el kernel crea el proceso
hasta que la ventana está dibujada (incluye cargar las bibliotecas dinámicas).

Metas (PLAN.md): arranque < 1 s, RSS < 30 MB, binario < 3 MB.

## Fase 0 (2026-12-16)

| Programa | Binario | Arranque (en caliente) | RSS máx. |
|---|---|---|---|
| mi_ofimatica_texto | 40 KB | 82–90 ms | 18.4–18.7 MB |
| mi_ofimatica_calc  | 73 KB | 98–130 ms | 19.2–19.6 MB |

### De dónde sale la memoria
`pmap -x` de `mi_ofimatica_calc`: de 19.4 MB residentes solo **3.4 MB son memoria
privada** (*dirty*: el montón del programa y de FLTK). El resto son páginas de
bibliotecas compartidas (libc, libstdc++, FLTK, cairo, pango, harfbuzz, freetype, X11),
que el escritorio LXQt ya tiene cargadas, así que el costo real de abrir un módulo
más es de unos pocos MB.

### Hallazgos
- En la máquina de desarrollo (Wayland, pantalla HiDPI) el mismo binario usa ~100 MB:
  ese número no representa al equipo viejo. **Siempre medir en la ASUS.**
- `fltk-config --cxxflags` trae las banderas de compilación de Arch (`-g`, `-flto`):
  el Makefile ahora solo toma sus `-I`/`-D` y enlaza con `-s`. Los binarios pasaron
  de 430 KB/1 MB a 40/73 KB.
- `-Os` contra `-O2` no importa por ahora: nuestro código es < 100 KB; lo que pesa son
  las bibliotecas del sistema. Se queda `-O2`.
- No hace falta recompilar FLTK sin pango: la memoria ya está dentro de la meta.
  (Se hizo después igual, por el arranque: ver «FLTK sin pango ni cairo».)

## Fase 1 (2026-12-16): texto con formato

| Operación en la ASUS | Tiempo |
|---|---|
| Abrir un Markdown de 127 KB (300 párrafos) al arrancar | 0.5–0.7 s en caliente (1.4 s la primera vez, en frío) |
| Exportar ese documento a PDF (36 páginas, `--pdf`) | 4.7 s → **1.26 s** |
| Exportar un documento de una página a PDF | 0.27 s |
| RSS con el documento de 127 KB abierto | 21.5 MB |

Optimizaciones del PDF: medir texto con pango cuesta ~0.2 ms por llamada en el C-60.
Se guarda el ancho de cada palabra (las palabras se repiten mucho) y se juntan las
palabras seguidas con el mismo formato para dibujar una vez por línea en vez de
una vez por palabra.

Limitación conocida: `Fl_Text_Display` usa un único alto de línea para todo el
texto, así que en pantalla los títulos son apenas más grandes (+6/+3/+1 pt) y se
distinguen por color y negrita; en el PDF y en el ODT tienen su tamaño real.

## Fase 2a (2026-12-16): motor de la hoja de cálculo

Prueba `formula: rendimiento de una cadena de 10000 celdas` (A2=A1+1, ..., A10000,
más una SUMA de toda la columna), corrida en la ASUS con el binario de pruebas:
**91.7 ms para dos recálculos completos** (cambiar A1 recalcula las 10 000 celdas).
Meta del plan: < 100 ms por recálculo. ✔

Claves: almacenamiento disperso (`unordered_map` por hoja), fórmulas compiladas
una sola vez a un árbol, grafo de dependencias (celda → fórmulas que la leen, más
una lista de rangos) y cálculo diferido sin recursión (pila propia), así que una
cadena larga no agota la pila.

## Fase 2b (2026-12-16): interfaz de la hoja de cálculo

Medido en la ASUS con `scripts/medir.sh`:

| Programa | Arranque | RSS |
|---|---|---|
| mi_ofimatica_calc | 188 ms | 20.3 MB |
| mi_ofimatica_texto | 94 ms | 21.4 MB |

Lo que se aprendió: `Fl_Table::row_height_all()` recalcula la tabla por cada
fila, así que con 65 536 filas el programa no terminaba de arrancar. Se fija el
alto con una sola fila y luego se amplía a 65 536 (FLTK copia el último alto).
El arranque de calc sube de ~100 ms a ~190 ms por los vectores de alto y ancho
de las 65 536 filas y 1 024 columnas. Está dentro del presupuesto (< 1 s).

Probado en la ASUS con guiones de teclado y ratón:
- copiar y pegar un rango con las fórmulas desplazadas;
- negrita y selección con Shift;
- arrastrar el asa de relleno (serie 3, 2 → 1, 0, −1, −2);
- una hoja nueva con referencia a otra hoja;
- Guardar como ODS. El archivo pasa `unzip -t` y se vuelve a abrir con las dos hojas.

## Fase 3 (2026-12-16): presentaciones

| Programa | Arranque | RSS |
|---|---|---|
| mi_ofimatica_presenta | 99 ms | 20.3 MB |

Probado en la ASUS con un guion de teclado y ratón:
- editar el título con doble clic y crear una diapositiva con Ctrl+M;
- insertar una imagen de 2000×1200. Se guarda reducida a 1280×768 en PNG (8 KB dentro del ODP);
- Guardar como ODP. El archivo pasa `unzip -t`, y `--pdf` lo exporta a 2 páginas A4 horizontales;
- el modo presentación (F5) a pantalla completa, avanzando con la flecha derecha.

Decisiones:
- Las miniaturas se dibujan una vez en una imagen (`Fl_Image_Surface`) y se
  vuelven a dibujar solo si cambia esa diapositiva.
- Las imágenes escaladas se guardan en caché por tamaño. Escalar una foto en el C-60 se nota.
- En el modo presentación, la diapositiva siguiente se dibuja de antemano en una imagen.
- La ventana de presentación es modal. Sin eso, el editor recuperaba el foco y las flechas no llegaban.
- FLTK no tiene codificador JPEG, así que las imágenes reducidas se guardan en
  PNG. Las que ya caben en 1366×768 se guardan tal cual, sin recomprimir.

## Fase 4 (2026-12-16): lanzador, estilo e instalación

| Programa | Arranque | RSS |
|---|---|---|
| mi_ofimatica (lanzador) | 166 ms | 19.9 MB |
| mi_ofimatica_calc | 181 ms | 20.2 MB |
| mi_ofimatica_presenta | 92 ms | 20.2 MB |
| mi_ofimatica_texto | 93 ms | 21.4 MB |

El tema `gleam` y el ícono de ventana dibujado por código no cambian ni el
tiempo de arranque ni la memoria. El lanzador reemplaza su proceso por el del
programa elegido (`execv`), así que no queda ocupando memoria.

`make estatico` deja en `dist/estatico/` los cuatro programas con FLTK y
libstdc++ incluidos (`ldd` ya no los lista). X11, cairo, pango y fontconfig
siguen siendo del sistema. Para distros viejas hay que compilarlo en la más
vieja que se quiera soportar, porque glibc solo es compatible hacia adelante.

## Fase 5 (2026-12-16): extras

- **XLSX**: lectura propia con zlib y el XML de `comun/`. Lee textos compartidos,
  fórmulas (incluidas las compartidas, que se desplazan), formatos de número,
  negrita y anchos de columna. Si una fórmula usa una función desconocida, se
  queda el valor que guardó Excel.
- **Gráficos**: se dibujan con las primitivas de FLTK, sin bibliotecas extra. En
  la ASUS, la ventana del gráfico abre al instante con el ejemplo de 3 filas.
- **Pegar una tabla en el texto**: probado con pruebas unitarias. El pegado
  real entre dos programas no se pudo automatizar en la ASUS, porque no tiene
  `xclip` y el portapapeles de X desaparece al cerrar el programa que copió.

## Archivos dañados (2026-12-16)

- Límites: 256 MB por archivo, 64 MB por entrada del ZIP ya descomprimida,
  2 millones de nodos XML (unos 240 MB de árbol) y 24 megapíxeles por imagen.
  El tamaño de la imagen se lee de su cabecera antes de decodificarla.
- `tests/test_robustez.cpp` daña ODT, DOCX, ODS, XLSX y ODP de unas 1 700 formas:
  truncados, bytes cambiados y XML interno roto. `make asan` corre todo con
  AddressSanitizer y UBSan. Con `FUZZ=40` se probaron unos 68 000 archivos
  dañados sin errores de memoria.
- Se arregló una búsqueda cuadrática en las entidades XML (`&` sin `;`):
  2 millones de `&` ahora se leen en milisegundos.
- En la ASUS, un ODS truncado y un archivo de 300 MB se rechazan con su mensaje.

## Arranque medido hasta el primer dibujo (2026-12-16)

La medición anterior tomaba el tiempo antes de que el servidor X mostrara la
ventana, así que el primer dibujo (y la carga de la primera fuente) quedaba
fuera. Ahora `medirArranqueSiSePide()` espera el `expose` (`wait_for_expose`).

| Programa | Antes (sin dibujo) | Ahora (dibujada) |
|---|---|---|
| mi_ofimatica | 166 ms | 274–279 ms |
| calc | 186 ms | 273–285 ms |
| presenta | 92 ms | 265–269 ms |
| texto | 93 ms | 284–293 ms |

Desglose en la ASUS, para calc: ~70 ms hasta `main` (cargar bibliotecas),
~33 ms de `estilo_visual::aplicar` (abre la pantalla), ~15 ms de la tabla y
~70 ms del primer `fl_font` (inicializar Xft y fontconfig, con pango). El resto
es el primer dibujo. Con `make estatico` el arranque baja a ~250 ms y la memoria
en 2,5 MB. Todo sigue muy por debajo del presupuesto de 1 s.

## FLTK sin pango ni cairo (2026-12-17)

`scripts/fltk_ligero.sh` compila FLTK 1.4.5 solo para X11 + Xft (sin pango,
cairo, glib ni Wayland) en `terceros/fltk`, y el Makefile lo enlaza estático si
existe. Cada programa carga 24 bibliotecas en vez de 52. Medido en la ASUS con
`scripts/medir.sh`, tres rondas alternando las dos versiones:

| | FLTK del sistema (pango) | FLTK ligero |
|---|---|---|
| Arranque hasta el primer dibujo | 263–291 ms | 167–205 ms |
| RSS | 19.6–21.6 MB | 11.9–13.3 MB |
| Binarios | 85–700 KB | 0.7–1.5 MB (FLTK adentro) |

El texto en español se ve igual en pantalla. Sin pango no hay reemplazo de
símbolos que la fuente no tiene (✓ sale como un cuadro).

FLTK sin pango no sabe hacer PDF (`Fl_PDF_File_Surface` lo exige), así que el
PDF es propio: `comun/pdf.cpp` escribe el archivo (fuentes estándar del PDF con
WinAnsiEncoding, imágenes con zlib) y `comun/superficie_pdf.cpp` es una
superficie de FLTK que traduce `fl_rectf`, `fl_draw`, imágenes, recortes,
pastel... a operadores de PDF. `fl_width` mide con las métricas de Adobe, así
que lo maquetado coincide con lo impreso. Se usa con los dos FLTK.

| Exportar a PDF en la ASUS | Antes (pango) | Ahora |
|---|---|---|
| Documento de una página (`--pdf`) | 0.27 s | 0.02 s |
| Markdown de ~110 KB (30 páginas) | 1.26 s (127 KB, 36 páginas) | 0.11 s |

`--pdf` ya no necesita pantalla. El PDF de una página pesa 1.3 KB porque no
incrusta fuentes. `scripts/probar_pdf.sh` exporta las muestras y comprueba el
texto con `pdftotext`; la integración continua lo corre con el FLTK ligero.

