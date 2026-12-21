# Segundo análisis: mejoras, optimizaciones y correcciones (21 de diciembre de 2026)

Revisión completa del proyecto después de las secciones 9 a 15 de
`docs/analisis_2026-12-21.md`: el widget de párrafos, el interlineado, la
sangría, la ortografía y las tablas. Ese informe sigue valiendo; aquí no se
repite lo que ya está hecho.

## 1. Cómo se revisó

- **Código**: se leyeron las partes con más riesgo de los cuatro programas
  (unas 18 300 líneas de C++):
  - lo común: ZIP, XML, archivos, configuración, autoguardado y recuperación;
  - los lectores y escritores de formatos;
  - buscar y reemplazar, el orden de la hoja, las funciones de texto, el
    deshacer de las presentaciones, la impresión, el corrector y el instalador.
- **Compilador** con advertencias extra (`-Wshadow -Wnull-dereference
  -Wduplicated-cond -Wlogical-op -Wformat=2`, entre otras). No hay
  advertencias graves: 13 variables que tapan a otras del mismo nombre y un
  formato no literal (§6).
- **Programas de prueba** propios, que usan el modelo sin pantalla, para
  confirmar cada sospecha (§2).
- **En la ASUS** (AMD C-60), con la interfaz real y la configuración aislada:
  - archivos en Latin-1, con CRLF y con un carácter nulo;
  - Reemplazar con acentos;
  - Reemplazar todos en un documento grande;
  - abrir un ODT de 12 000 párrafos.

  La configuración real de la ASUS quedó igual y no quedaron archivos ni
  procesos de prueba.

## 2. Errores confirmados

Ordenados por gravedad. Todos se reprodujeron, salvo los marcados «sin
probar». Los marcados ✅ ya están corregidos (§9).

| # | Error | Dónde | Gravedad |
|---|---|---|---|
| E1 | ✅ *Corregido (§9).* **Un CSV o TXT en Latin-1 se guarda como ODS u ODT con XML inválido.** Es lo normal al exportar desde Excel en un Windows en español («Año» queda como el byte 0xF1). Mi Ofimática lo vuelve a abrir porque su lector es permisivo, pero **LibreOffice y Excel no lo abren**: el archivo parece dañado. Probado: `deCsv` → `guardarOds` → `content.xml` no es UTF-8 válido y un lector XML lo rechaza. | `libro.cpp` (`deCsv`), `editor.cpp` (lector .txt), `xml.cpp` (`escapar`) | **Alta** |
| E2 | ✅ *Corregido (§9).* **Un ODT con `&#0;` corta el documento.** El lector deja un byte nulo y el editor carga el texto con `c_str()`: en la ASUS se vio solo «antes», y todo lo demás se pierde al guardar. `&#xD800;` deja UTF-8 inválido. Un .txt en UTF-16 (el «Unicode» del Bloc de notas) también tiene nulos y se corta igual (sin probar). | `xml.cpp` (`utf8`), `editor.cpp:489` | **Alta** (pérdida de datos) |
| E3 | ✅ *Corregido (§9).* **Ordenar en la hoja no respeta el español.** Resultado real: `ala Nube oso zorro Álvaro Ñandú Óscar árbol`. Las palabras con tilde y la ñ quedan al final, y «árbol» después de «Óscar», porque `mayusculas()` de `libro.cpp` solo convierte ASCII. | `libro.cpp:20, 498` | **Media-alta** |
| E4 | ✅ *Corregido (§9).* **MAYUSC y MINUSC no cambian las letras con tilde**: `MAYUSC("año ñandú")` = «AñO ñANDú», `MINUSC("ÁRBOL")` = «Árbol». | `formula.cpp:881` | Media |
| E5 | ✅ *Corregido (§9).* **«Reemplazar» se salta coincidencias con tilde** si están en otra caja. Al buscar «acción» sin distinguir mayúsculas, la búsqueda de FLTK encuentra «ACCIÓN», pero `igualesSinMayusculas` solo compara ASCII: no reemplaza y pasa a la siguiente. En la ASUS quedó «ACCIÓN y X y X». | `buscar.cpp:86`, `plataforma.cpp:91` | Media |
| E6 | **La letra elegida no se guarda en el documento.** *Ver → Letra* y Ctrl+= cambian solo la vista. El ODT siempre dice Liberation Sans 11 pt, así que en LibreOffice se ve con otra letra y otro largo. Además, al imprimir se usan los márgenes de la impresora, no los 2,5 cm del ODT. | `odt.cpp:76, 101`, `impresion.cpp:263` | Media |
| E7 | **Guardar cambia los permisos y rompe los enlaces.** `archivo::escribir` crea un archivo nuevo y lo renombra encima. Un documento privado (0600) queda legible por todos (0644), y un enlace simbólico se convierte en un archivo común. No se sincroniza la carpeta después del `rename`, así que un corte de luz justo después puede dejar el archivo viejo. | `archivo.cpp:20` | Media |
| E8 | **La copia recuperada se borra en cuanto se abre.** Si el programa vuelve a cerrarse de golpe antes del próximo autoguardado (60 s), se pierde también la copia. Bastaría con renombrarla a la del proceso nuevo. | `gestor_archivo.cpp:424` | Media |
| E9 | **El autoguardado falla en silencio** (disco lleno, carpeta sin permiso): no hay ningún aviso y el usuario cree que tiene copia. | `gestor_archivo.cpp:81-118` | Media |
| E10 | **El mismo archivo se puede abrir en dos ventanas** sin aviso, y gana el último que guarda. LibreOffice usa un archivo de bloqueo (`.~lock.*#`). | `gestor_archivo.cpp` | Media |
| E11 | **Si un archivo no se puede abrir, se vacía el que estaba abierto.** No se pierden datos (antes se pregunta si guardar), pero sorprende. Conviene cargar en un modelo aparte y cambiarlo solo si todo salió bien. | `gestor_archivo.cpp:190` | Baja-media |
| E12 | ✅ *Corregido (§9).* **CRLF**: un .txt de Windows deja `\r` en el texto. No se ve, pero las líneas nuevas se guardan con `\n` (fin de línea mezclado), y en el ODT el `\r` llega como un carácter de control. | `doc_texto.cpp:181` | Baja |
| E13 | **Markdown escribe escapes que otros programas no entienden**: «5*3» sale como `\5\*3` y «100%» como `\100%`. En CommonMark solo se escapan signos, así que GitHub muestra la barra. Los espacios al principio de un párrafo se pierden al reabrir. | `markdown.cpp` | Baja |
| E14 | **El conteo de palabras incluye las viñetas y los números de lista** («• uno» cuenta 2). La barra dice «Línea» pero cuenta párrafos, y no dice en qué página se está. | `editor.cpp:1399` | Baja |
| E15 | **Las copias de recuperación son legibles por otros usuarios** (carpeta 0755, archivos 0644). En Arch el home es 0700, pero en Debian y Ubuntu viejos es 0755. | `plataforma.cpp:344` | Baja |
| E16 | **Windows**: si no está junto al programa, la DLL de Hunspell se busca solo por su nombre, y Windows la puede tomar de la carpeta actual (secuestro de DLL). Hay que cargarla solo con la ruta completa. Sin probar: no hay compilación para Windows aquí. | `corrector.cpp:143` | Baja |
| E17 | **Los botones de los diálogos no tienen atajo con Alt** (Buscar, Reemplazar, Ortografía, Tabla), y quien usa solo el teclado tiene que contar Tabs. Sin probar: el diálogo *Formato de celdas* usa `Fl_Spinner`, que en Mi Texto no dejaba que Enter llegara al botón (§15 del informe anterior). | diálogos | Baja |

**Una solución para E1 a E5 y E12**: un módulo `comun/utf8` con validar,
convertir desde CP1252, mayúsculas y minúsculas de Latin-1, comparar sin
mayúsculas y una clave para ordenar en español (a = á, n < ñ < o). Hoy hay tres
versiones distintas de `mayusculas()`/`minusculas()` (en `formula.cpp`,
`libro.cpp` y `busqueda.cpp`) y una en `plataforma.cpp`. Con ese módulo:

- los lectores de .txt y .csv detectan UTF-8, UTF-16 con BOM o CP1252 y
  convierten todo a UTF-8 al abrir. Al guardar se puede conservar la
  codificación original, o avisar;
- `xml::escapar` cambia lo que no sea UTF-8 válido por U+FFFD. Así ningún
  archivo guardado queda ilegible, venga de donde venga;
- el lector XML descarta `&#0;`, los sustitutos sueltos y los caracteres de
  control que XML no admite.

## 3. Optimización

Medido en la ASUS:

| Prueba | Resultado |
|---|---|
| Abrir un ODT de 12 000 párrafos (860 KB de texto) | 0,58 s, 30 MB |
| Abrir un .txt de 4 000 líneas | 0,44 s, 24 MB |
| Abrir una tabla de 3 000 filas (del informe anterior) | 0,40 s, 24 MB |
| **Reemplazar todos, 8 000 coincidencias, en el .txt de 4 000 líneas** | **unos 17 s con la ventana congelada** |

| # | Qué | Dónde | Impacto |
|---|---|---|---|
| R1 | **Reemplazar todos** llama a `buffer->replace` una vez por coincidencia. Cada llamada mueve el resto del texto, avisa al editor (deshacer, estilos, ortografía) y vuelve a maquetar. Lo rápido es armar el texto nuevo, con sus estilos, en una pasada y reemplazar todo el tramo de una vez: un solo paso de deshacer y una sola maquetación. Debería bajar de 17 s a menos de 0,5 s. Lo mismo vale para «Reemplazar todos» de la hoja (sin medir). | `buscar.cpp:105` | **Alto** |
| R2 | **Autoguardado de la hoja**: armar el XML de 50 000 celdas todavía ocupa ~0,65 s del hilo de la interfaz (pendiente de O2). Hay que perfilar `xml::Escritor` (concatena `std::string` atributo por atributo y escapa cada valor aunque no haga falta) y `guardarOds`, o copiar las celdas y armar el XML en el otro hilo. | `xml.cpp`, `ods.cpp` | Medio |
| R3 | **`combinadaEn()`** recorre todas las celdas combinadas por cada celda que se dibuja (pendiente O3). Un XLSX con cientos de celdas combinadas se desplaza lento. Bastaría un índice por fila. | `libro.cpp`, `vista_tabla.cpp` | Medio |
| R4 | **Deshacer en las presentaciones redibuja todas las miniaturas** (`invalidar(-1)`). Con 100 diapositivas con fotos, cada Ctrl+Z las vuelve a reducir. Basta invalidar las que cambiaron (comparando con `==`, que ya existe). | `presenta/editor.cpp:736` y otros 10 lugares | Bajo-medio |
| R5 | El lector de ZIP busca cada entrada recorriendo la lista. Con un XLSX de miles de entradas (imágenes, hojas) conviene un mapa. | `zip.cpp:144` | Bajo |
| R6 | La barra de estado de Mi Texto cuenta todas las palabras después de cada pausa (O4). En 860 KB se nota poco, pero sería gratis contar solo el párrafo cambiado. | `editor.cpp:1403` | Bajo |
| R7 | Imágenes borradas de una presentación siguen en memoria hasta guardar (O5). | `presentacion.cpp` | Bajo |
| R8 | Medir `make estatico` con el FLTK ligero, `-Os` y `-flto` en la ASUS (O6), y elegir el paquete por defecto con números. | `Makefile` | Bajo |

## 4. Interfaz y experiencia de uso

**Siguen pendientes del informe anterior** (ninguno está hecho):

- **Común**:
  - U1: barra de herramientas con Nuevo, Abrir, Guardar, Imprimir, Deshacer.
  - U2: menú Ayuda, con el manual dentro del programa y la lista de atajos.
  - U3: *Archivo → Nueva ventana*.
  - U4: arrastrar un archivo sobre la ventana para abrirlo.
  - U5: un diálogo de archivos más grande, con accesos a Documentos,
    Escritorio y USB, y el nativo en Windows.
  - U6: recordar el tamaño y la posición de la ventana.
  - U7: vista previa de impresión.
  - U8: cuadros multilínea planos y blancos.
  - U9: plantillas.
  - U10: aviso discreto al autoguardar.
- **Hoja**:
  - C-UX1: botones Σ y *fx*.
  - C-UX2: autocompletar funciones.
  - C-UX3: zoom.
  - C-UX4: suma y promedio de la selección en la barra de estado.
- **Presentaciones**:
  - P-UX1: vista del presentador.
  - P-UX2: copiar y pegar cuadros y diapositivas.
  - P-UX3: clic derecho sobre un cuadro.

**Nuevos**:

- **Buscar**:
  - avisar «se llegó al final, se sigue desde el principio»;
  - opciones «Palabra completa» y «Sin importar tildes» (quien escribe sin
    tildes busca «accion» y no encuentra «acción»).
- **Mi Texto**:
  - menú **Insertar**: fecha, caracteres especiales (€, ½, Ω, «»), salto de
    página (Ctrl+Enter, como en LibreOffice y Word) y, más adelante, imagen;
  - la barra de estado con «Página 3 de 10»;
  - tamaño de letra de un tramo (hoy solo los títulos cambian de tamaño).
- **Atajos con Alt** en todos los diálogos (E17).
- **Accesibilidad**:
  - FLTK no habla con los lectores de pantalla (Orca, NVDA). Hay que decirlo en
    el manual y, como mínimo, cuidar el contraste alto y el foco visible.
  - Probar la escala de 200 %, que está pendiente.
- **Hoja**:
  - un cuadro con el nombre de la celda («A1»), donde también se pueda
    escribir para ir a una celda;
  - al abrir un CSV, preguntar el separador y la codificación cuando haya
    dudas.
- **Mensajes**: «No se pudo guardar» debería decir por qué (sin permiso, disco
  lleno, USB sacado) con el texto de `errno`.

## 5. Funciones que faltan

**Mi Texto** (de más a menos pedido):

1. Imágenes dentro del texto.
2. Configurar la página: tamaño, márgenes y orientación, guardados en el ODT.
3. Encabezado y pie con texto propio.
4. Color de letra y resaltado.
5. Guardar la letra y el tamaño en el documento (E6).
6. Salto de página.
7. Contar las palabras de la selección.
8. Guardar en DOCX. Word abre ODT, pero muchos usuarios no lo saben.
9. Tablas: anchos de columna propios, celdas combinadas y bordes a elección
   (hoy son simples).
10. Notas al pie e índice automático, para trabajos escolares.

**Mi Hoja de Cálculo**:

1. **Funciones**: hay 35. Faltan muchas de las que más se usan:
   - condicionales: PROMEDIO.SI, CONTAR.SI.CONJUNTO, SUMAR.SI.CONJUNTO;
   - búsqueda: BUSCARH, BUSCARX, INDICE, COINCIDIR;
   - matemáticas: RESIDUO, POTENCIA, TRUNCAR, PRODUCTO, SUMAPRODUCTO,
     ALEATORIO.ENTRE;
   - estadística: MEDIANA, MODA, DESVEST, JERARQUIA, CONTAR.BLANCO;
   - texto: TEXTO, VALOR, SUSTITUIR, HALLAR, ENCONTRAR, NOMPROPIO;
   - fechas: DIASEM, DIAS, HORA, MINUTO;
   - información: ESBLANCO, ESNUMERO;
   - finanzas: PAGO.
2. **Filtros** (autofiltro).
3. Ajustar el texto en la celda y alto de fila variable.
4. Cursiva, subrayado y tamaño por celda.
5. Pegado especial: solo valores, solo formato, transponer.
6. Formato condicional simple.
7. Inmovilizar filas y columnas en cualquier celda, y ocultarlas.
8. Comentarios en celdas.
9. Imprimir con área de impresión, ajustar a una página y repetir títulos.
10. Mover hojas arrastrando la pestaña.
11. Gráfico dentro de la hoja, guardado en el ODS.
12. Guardar en XLSX.

**Mis Presentaciones**:

1. Imprimir, con folletos de 2, 4 o 6 diapositivas por página.
2. Copiar y pegar (P-UX2).
3. Formas simples: rectángulo, elipse, línea y flecha.
4. Alinear a la derecha y justificar; elegir la letra.
5. Número de diapositiva.
6. Tablas simples: se puede reutilizar lo de Mi Texto.
7. Revisar la ortografía: Hunspell ya está, falta conectarlo.
8. Buscar y reemplazar.
9. Fundido opcional entre diapositivas.
10. Exportar a PNG o JPEG.
11. Guardar en PPTX.

**Común**:

- La ortografía también en la hoja.
- PDF con letras incrustadas, para lo que no entra en WinAnsi (ő, ≥, griego,
  emoji).
- Plantillas (U9).

## 6. Calidad del código y pruebas

- **Un solo módulo de texto Unicode** (ver la solución de E1 a E5 al final de
  §2): hoy hay cuatro funciones de mayúsculas y minúsculas, cada una con su
  error.
- **Variables que tapan a otras** (`-Wshadow`):
  - una que conviene arreglar: `double n` en `formula.cpp:794` tapa al nodo
    `n` en IZQUIERDA, DERECHA y EXTRAE; hoy no falla, pero es una trampa;
  - el resto es cosmético: `calculo.cpp:721`, `libro.cpp:685`,
    `superficie_pdf.cpp` (7), `presenta/editor.cpp:594`, `pptx.cpp:222` y
    `texto/editor.cpp:249`.

  Se puede agregar `-Wshadow` al Makefile después de corregirlas.
- **Pruebas automáticas de la interfaz**: el simulador de teclas
  (`MI_OFIMATICA_TECLAS`) ya existe. En la integración continua, con Xvfb, se
  pueden correr guiones que tecleen, guarden y comparen el archivo guardado
  (por ejemplo, insertar una tabla, llenarla y comparar el Markdown). Hoy esas
  pruebas se hacen a mano con capturas.
- **Fuzzing** de los lectores con libFuzzer o AFL: ZIP, XML, ODT, ODS, ODP,
  DOCX, XLSX, PPTX y CSV. Ya hay más de 1 700 archivos dañados en las pruebas;
  el fuzzing encuentra los que nadie imaginó. El caso `&#0;` (E2) es de ese
  tipo.
- **Pruebas nuevas** para E1 a E5, E12 y E13, con los mismos casos de este
  informe.
- `Editor` de Mi Texto (1 419 líneas) y `AreaTexto` (1 452) crecieron mucho.
  Conviene mover las tablas a `tabla_texto.cpp` y el menú contextual a su
  propio archivo.

## 7. Distribución y compatibilidad

- **Instalador**: baja el paquete de GitHub sin comprobar su suma SHA-256
  (`fltk_ligero.sh` sí la comprueba). Hay que publicar la suma con cada versión
  y verificarla.
- **32 bits (i686)**: muchas laptops viejas tienen Atom o Pentium M. Hoy no hay
  paquete; `instalar.sh` dice que no hay paquete para esa arquitectura.
- **Windows**: la compilación no se probó desde los cambios del 21 de
  diciembre (hilos, `plataforma::lanzar`, tablas). Revisar también E16.
- **Microsoft Office**: probar con Office real los ODT, ODS y ODP guardados,
  y las tablas en ODT. LibreOffice no está instalado aquí ni en la ASUS.
- **AppImage** e iconos PNG de 48 y 64 px (`mejoras.md`, punto 15).
- **Traducción**: las cadenas están en el código. Si se quiere llegar a otros
  países, hace falta un archivo de cadenas.

## 8. Orden sugerido

1. **E1 + E2 + E12**: el módulo `utf8`, convertir al abrir .txt y .csv, y
   sanear el XML al escribir. Evita archivos que otros programas no abren y
   pérdidas de texto. Es lo más urgente.
2. **E3, E4, E5**: ordenar, MAYUSC/MINUSC y Reemplazar con tildes. Usan el
   mismo módulo; es poco trabajo después del punto 1.
3. **R1**: Reemplazar todos en una pasada.
4. **E7, E8, E9, E10**: guardar conservando los permisos, la copia recuperada
   que no se borra, el aviso cuando falla el autoguardado y el bloqueo de un
   archivo abierto en otra ventana.
5. **E6**: la letra y el tamaño guardados en el documento, y configurar la
   página.
6. U1 y U2 (barra de herramientas y Ayuda), y C-UX1 (Σ). Son lo que más se
   nota para usuarios nuevos.
7. Funciones de la hoja (PROMEDIO.SI, CONTAR.SI.CONJUNTO, BUSCARX, RESIDUO…) y
   filtros.
8. Imágenes en Mi Texto, e imprimir y copiar y pegar en las presentaciones.
9. Pruebas de interfaz en la integración continua, y fuzzing.
10. i686, AppImage, y probar Windows y Office.

## 9. Corregido el 21 de diciembre: codificación y tildes (E1 a E5 y E12)

**Qué cambió**
- **Módulo nuevo `src/comun/utf8.cpp`**. Tiene:
  - validar y sanear UTF-8;
  - leer archivos de texto en UTF-8 (con o sin BOM), UTF-16 (con o sin BOM) y
    Windows-1252 (que incluye Latin-1), y volver a escribirlos igual;
  - fines de línea CRLF;
  - mayúsculas y minúsculas de Latin-1, Latin extendido A, griego y cirílico,
    sin cambiar el largo en bytes;
  - una clave de orden en español (á = a, ñ entre n y o).

  Reemplaza a las cuatro funciones de mayúsculas que había. Se quitó
  `plataforma::igualesSinMayusculas`.
- **E1**:
  - los .txt, .md y .csv se convierten a UTF-8 al abrirse;
  - `Libro::deCsv` también convierte, así que pegar o abrir por otro camino da
    lo mismo;
  - `xml::escapar` cambia cualquier byte que no sea UTF-8 por U+FFFD: ningún
    ODT, ODS u ODP vuelve a salir con XML inválido.
- **E2**:
  - el lector XML descarta `&#0;`, los controles y los sustitutos;
  - si el XML trae bytes nulos o inválidos, se lee saneado;
  - `Editor::ponerDocumento` quita cualquier byte nulo que quede, sin
    desalinear los estilos.
- **E12**: los `\r` ya no quedan en el texto.
- **Guardar como estaba**: un .txt o .csv se guarda con su codificación y sus
  fines de línea originales. Si algo no entra en Latin-1, se guarda en UTF-8
  con BOM. Un CSV nuevo va en UTF-8 con BOM, que Excel lee con las tildes bien.
- **E3**: Ordenar usa la clave en español, calculada una vez por fila.
- **E4**: MAYUSC y MINUSC usan el módulo nuevo.
- **E5**: Reemplazar y la búsqueda de la hoja comparan las tildes sin
  distinguir mayúsculas.
- Las comparaciones de texto en fórmulas (`<`, `>`, `=`, BUSCARV, CONTAR.SI)
  ordenan en español; «a» = «A», pero «a» ≠ «á».

**Pruebas**
- 6 pruebas nuevas (`tests/test_utf8.cpp`):
  - validar y sanear;
  - las codificaciones de ida y vuelta, con UTF-16 y emoji;
  - mayúsculas, comparar y ordenar;
  - el XML saneado al leer y al escribir;
  - un ODT con `&#0;`;
  - la hoja con tildes, y un CSV en Latin-1 que se guarda como ODS en UTF-8
    válido.
- **107 pruebas, 0 fallos**: aquí, con ASan y UBSan, y en la ASUS (3 034
  chequeos, con Hunspell).
- **En la ASUS**, con la interfaz:
  - el .txt en Latin-1 con CRLF se abre bien. Al agregar «xyz €» y guardar,
    siguió en Latin-1 y con CRLF (el € quedó como el byte 0x80);
  - el ODT con `&#0;` muestra todo el texto («antesdespuesxy»); antes mostraba
    solo «antes»;
  - Reemplazar «acción» por «X» cambió las tres: «X y X y X»;
  - el CSV en Latin-1 abre con las tildes bien. Ordenado quedó «ala, Álvaro,
    Nombre, Nube, ñandú, Óscar, Zoe», y al guardarlo siguió en Latin-1 y con
    CRLF.
- Con el programa de prueba del §2, el `content.xml` de un ODS hecho desde un
  CSV en Latin-1 ahora es UTF-8 válido y un lector XML lo acepta.

**Encontrado al probar (sin corregir)**
- **Ordenar sin seleccionar** toma la primera fila como títulos solo si la de
  abajo no es texto. En una lista de nombres y ciudades, la fila «Nombre,
  Ciudad» se ordenó con los datos. Conviene preguntar, como LibreOffice («El
  rango tiene encabezados»), o fijarse si la primera fila está en negrita.
- **El CSV cambia de separador al guardar**: se abrió con `;` y se guardó con
  `,`, porque el separador sale de la configuración regional del sistema y no
  del archivo. Hay que recordar el separador con que se abrió, igual que ahora
  se recuerda la codificación.

