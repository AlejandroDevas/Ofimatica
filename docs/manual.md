# Mi Ofimática: manual de uso

Mi Ofimática es un conjunto de programas de oficina pensado para computadoras
viejas (2 GB de RAM, procesadores de dos núcleos de hace diez años). Cada
programa abre en menos de un segundo y usa unos 20 MB de memoria.

| Programa | Para qué sirve | Guarda en |
|---|---|---|
| **Mi Ofimática** (`mi_ofimatica`) | Pantalla de inicio: elegir qué crear o abrir un archivo reciente | — |
| **Mi Texto** (`mi_ofimatica_texto`) | Cartas, tareas, informes | ODT; también Markdown y texto. Abre DOCX |
| **Mi Hoja de Cálculo** (`mi_ofimatica_calc`) | Cuentas, listas, presupuestos | ODS; también CSV. Abre XLSX |
| **Mis Presentaciones** (`mi_ofimatica_presenta`) | Diapositivas para exponer | ODP; exporta a PDF. Abre PPTX |

ODT, ODS y ODP son los formatos de LibreOffice. Los archivos se pueden abrir
en LibreOffice, en Microsoft Office y en Google Docs. Cada cambio del programa
se comprueba abriendo sus archivos con LibreOffice.

## Común a todos

- **Archivo → Nuevo / Abrir / Guardar / Guardar como** (Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S).
  En *Guardar como*, la extensión decide el formato. Si el formato pierde algo
  (por ejemplo, CSV guarda solo la hoja actual), el programa avisa antes.
- **Archivo → Recientes**: los últimos 10 archivos.
- **Archivos de texto y CSV de Windows**: se abren bien aunque estén en Latin-1
  (Windows-1252, lo normal al exportar desde Excel en español) o en UTF-16 (el
  «Unicode» del Bloc de notas). Al guardar se usa la misma codificación y los
  mismos fines de línea, así el programa viejo que los usaba los sigue abriendo.
  Si se escribió algo que no existe en Latin-1 (por ejemplo, ő o un emoji), se
  guarda en UTF-8 para no perderlo. Un CSV nuevo se guarda en UTF-8 con la marca
  que Excel necesita para leer bien las tildes.
- **Orden y mayúsculas en español**: al ordenar, la á va con la a y la ñ después
  de la n; MAYUSC, MINUSC y buscar sin distinguir mayúsculas también funcionan
  con tildes.
- **Autoguardado**: cada minuto se guarda una copia aparte, aprovechando una pausa
  al escribir para no interrumpir. Si el programa se cierra mal (se cortó la luz,
  se colgó), la próxima vez ofrece recuperarla. Si quedaron copias de varios
  documentos, cada uno se recupera en su propia ventana.
- **Exportar a PDF** e **Imprimir** (Ctrl+P) en el menú Archivo. Al exportar se
  elige el tamaño (Carta, A4, Oficio; se recuerda) y la orientación.
- **Deshacer / Rehacer**: Ctrl+Z / Ctrl+Y (Ctrl+Shift+Z también rehace). En Mi Texto
  se deshacen también la negrita, los títulos y las listas.
- **Archivo → Accesibilidad** (también el botón del lanzador): *tamaño de la
  interfaz* agranda menús, botones, diálogos y la tabla o diapositiva del 100 al
  200 %. *Contraste alto* usa blanco y negro puros, con fondo blanco o con fondo
  negro y lo elegido en amarillo. El documento sigue en blanco con letra negra.
  Vale para todos los programas y se recuerda. Si la ventana ya no entra en la
  pantalla, se achica sola.
- En Windows la configuración se guarda en `%APPDATA%\mi_ofimatica` y las copias
  del autoguardado en `%LOCALAPPDATA%\mi_ofimatica`.
- Desde la terminal, cada programa abre el archivo que se le pase:
  `mi_ofimatica_calc cuentas.ods`. Con `--pdf entrada salida.pdf` convierte
  sin abrir ventana.

## Mi Texto

- **Formato**: Ctrl+B negrita, Ctrl+I cursiva, Ctrl+U subrayado. Los botones de
  la barra hacen lo mismo. Si no hay nada seleccionado, el formato se aplica a lo
  que se escriba a continuación.
- **Títulos**: Alt+1, Alt+2, Alt+3. Con Alt+0 se vuelve a párrafo normal.
- **Listas**: Ctrl+L con viñetas y Ctrl+Shift+L numeradas (o los botones
  «• Lista» y «1. Lista»). Enter sigue la lista; Enter en un elemento vacío la
  termina. Los números se acomodan solos al agregar o borrar elementos. Escribir
  «1. » al principio de un párrafo también empieza una lista numerada, y una
  lista puede empezar en cualquier número (por ejemplo «5. »).
- **Alinear párrafos**: Ctrl+E centra, Ctrl+R alinea a la derecha y Ctrl+J
  justifica (o los cuatro botones de rayas de la barra, o el menú *Formato*).
  Repetir el atajo vuelve el párrafo a la izquierda. Se ve igual en pantalla, en
  el PDF y al imprimir, y se guarda en el ODT (Markdown y texto no la guardan).
- **Interlineado**: Ctrl+1 sencillo, Ctrl+5 a 1,5 líneas y Ctrl+2 doble (o la
  lista «1 / 1,5 / 2» de la barra, o *Formato → Interlineado*). Vale para el
  párrafo donde está el cursor o para todos los seleccionados.
- **Sangría**: Ctrl+M la aumenta y Ctrl+Shift+M la reduce (o los dos botones con
  flecha de la barra). Hay dos medidas: todo el párrafo entra 1,25 cm o 2,5 cm
  (para citas en bloque). *Formato → Sangría → Primera línea* hace entrar solo
  el primer renglón 1,25 cm, como piden muchos trabajos escolares. Las listas no
  cambian: ya tienen la sangría de su viñeta.
- El interlineado y la sangría se ven en pantalla, en el PDF y al imprimir, se
  guardan en el ODT y se leen de los ODT y DOCX. Al apretar Enter el párrafo
  nuevo sigue con el mismo formato.
- **Números de página**: *Formato → Números de página al imprimir* (activado al
  empezar). Valen para imprimir y para el PDF, y se guardan con el documento.
- **Buscar** (Ctrl+F, siguiente con F3), **reemplazar** (Ctrl+H) e **ir a la línea** (Ctrl+G).
- **Vista**: el texto se ve en una columna del ancho de la hoja impresa, con
  los títulos de su tamaño real, así que los renglones se cortan casi igual que
  en el papel. Si la ventana es angosta o la letra está muy grande, la columna
  se ajusta a la ventana.
- **Ver**: tipo y tamaño de letra, zoom (Ctrl + rueda del ratón) y barra de
  estado con el conteo de palabras.
- **Tablas**: *Tabla → Insertar tabla...* (Ctrl+F12) pide columnas y filas.
  - Tab pasa a la celda siguiente y Shift+Tab a la anterior. El texto de la
    celda queda seleccionado, así lo que se escribe lo reemplaza. Tab en la
    última celda agrega una fila.
  - Enter agrega una fila debajo. Enter en una fila vacía la convierte en un
    párrafo: así se sale de la tabla.
  - *Tabla* (o el clic derecho dentro de la tabla) inserta filas arriba o abajo
    y columnas a la izquierda o a la derecha, y elimina la fila, la columna o la
    tabla. Todo se deshace con Ctrl+Z.
  - Borrar no une celdas ni filas: si se borra una selección que cruza varias
    celdas, las celdas quedan vacías. Una fila seleccionada entera sí se borra.
  - Lo que se copia de la hoja de cálculo (Ctrl+C) se pega en el texto como
    tabla. Lo que se copia de una tabla se pega en la hoja de cálculo celda por
    celda.
  - Se guardan en ODT y en Markdown (tablas con barras `|`), y se imprimen con
    sus bordes. Al abrir un ODT o un DOCX sus tablas se leen como tablas. En
    texto plano las celdas quedan separadas por tabuladores.
- **Ortografía** (como en LibreOffice). Requiere Hunspell y un diccionario de
  español; en Arch se instalan con `sudo pacman -S hunspell hunspell-es_any`.
  - *Herramientas → Subrayar errores de ortografía* (Shift+F7) subraya en rojo
    las palabras desconocidas mientras se escribe.
  - *Herramientas → Revisar ortografía...* (F7) recorre el documento desde el
    cursor, error por error, y al llegar al final sigue desde el principio. Para
    cada palabra se puede *Cambiar* (Enter) por lo que dice «Cambiar por» o por
    una sugerencia (doble clic en la lista), *Cambiar todas* las veces que
    aparece, *Omitir* esta vez, *Omitir todas* o *Agregar al diccionario*. Las
    letras subrayadas de los botones funcionan con Alt (Alt+C, Alt+T, Alt+O...).
    El texto se puede seguir corrigiendo a mano con la ventana abierta.
- **Clic derecho** (o la tecla Menú, o Shift+F10): cortar, copiar, pegar y
  seleccionar todo. Sobre una palabra subrayada en rojo, el menú propone hasta
  cinco palabras correctas: al elegir una, reemplaza la mal escrita con el mismo
  formato (negrita, cursiva...).
  - *Agregar al diccionario*: la palabra deja de marcarse, también en los
    próximos documentos. Se guarda en `~/.config/mi_ofimatica/diccionario_personal.txt`,
    un archivo de texto con una palabra por renglón que se puede editar a mano.
  - *Omitir todas*: deja de marcarla hasta que se cierre el programa.

## Mi Hoja de Cálculo

### Escribir
Escribe en una celda y confirma con Enter (baja) o Tab (avanza). Con Esc se
cancela. F2 o doble clic editan lo que ya hay. Para que un número quede como
texto, empieza con apóstrofo: `'0012`.

Se aceptan `50%`, `$1,200` y, en países con coma decimal, `3,5` y `1.234,5`.

### Fórmulas
Empiezan con `=`: `=B2*C2`, `=SUMA(D2:D10)`, `=SI(A1>10;"alto";"bajo")`.
Si la región usa coma decimal (España, Argentina, Colombia...), los argumentos
se separan con `;`.

- Referencias: `A1`, `$A$1` (fija al copiar), rangos `A1:C10` y otras hojas: `Hoja2!A1`, `'Mis datos'!B3`.
- Operadores: `+ - * / ^ &` (une textos), `%`, y comparaciones `= <> < > <= >=`.
- Funciones (en español o en inglés): SUMA, PROMEDIO, MAX, MIN, CONTAR,
  CONTARA, SI, Y, O, NO, REDONDEAR, REDONDEAR.MAS, REDONDEAR.MENOS, ABS,
  ENTERO, RAIZ, PI, CONCATENAR, LARGO, MAYUSC, MINUSC, IZQUIERDA, DERECHA,
  EXTRAE, ESPACIOS, SUMAR.SI, CONTAR.SI, BUSCARV, SI.ERROR, y de fechas HOY,
  AHORA, FECHA, DIA, MES, AÑO.
- `#N/A`: BUSCARV no encontró el valor.
- Errores: `#DIV/0!` (división por cero), `#REF!` (celda u hoja que no
  existe), `#NOMBRE?` (función desconocida), `#VALOR!` (texto donde va un
  número), `#CICLO!` (la fórmula se usa a sí misma). Si la fórmula está mal
  escrita, la barra de estado dice qué falta.

### Rangos, copiar y rellenar
- Seleccionar: Shift + flechas, arrastrar con el ratón, o clic en la letra de la
  columna o el número de la fila. La barra de estado muestra cuenta, suma y
  promedio del rango.
- Copiar y pegar (Ctrl+C / Ctrl+V): dentro de la hoja se copian las fórmulas
  (ajustando las referencias) y el formato. Desde o hacia otros programas viaja
  como tabla de texto.
- **Rellenar**: arrastra el cuadradito de la esquina del rango. Con `1` y `2` sigue
  `3, 4, 5...`; con fórmulas las va ajustando; con texto lo repite.
  Ctrl+D copia la primera fila hacia abajo y Ctrl+R hacia la derecha.

### Formato, hojas y datos
- **Formato → Celdas** (Ctrl+1): número con decimales, porcentaje, moneda,
  fecha, texto; alineación y negrita. Atajos: Ctrl+B negrita, Ctrl+Shift+4 moneda, Ctrl+Shift+5 porcentaje.
- **Colores y bordes**: en **Formato → Celdas** se eligen el color de fondo y el de
  la letra; **Formato → Bordes** pone líneas a todas las celdas, solo al contorno
  del rango o solo abajo, y las quita.
- **Formato → Combinar celdas** (Ctrl+M) une el rango elegido en una sola celda,
  por ejemplo para un título sobre varias columnas. Se conserva solo el contenido de
  la celda de arriba a la izquierda (si hay más, se pregunta antes). **Formato →
  Separar celdas** (Ctrl+Shift+M) las vuelve a separar. Las flechas saltan la
  combinada entera; no se puede ordenar un rango que tenga celdas combinadas.
- **Hoja → Fijar primera fila**: los títulos quedan a la vista al bajar por la tabla.
  Es de cada hoja y se guarda en el archivo (LibreOffice y Excel la respetan; al
  abrir sus archivos se toma si tienen congelada justo la primera fila).
- Ancho de columna: arrastra el borde de la letra de la columna, o **Formato → Ancho de columna**.
- **Hoja → Insertar / Eliminar filas** (Ctrl++ y Ctrl+-) y columnas (con Shift):
  actúan sobre las filas o columnas del rango elegido, y también están en el menú del
  clic derecho. Las fórmulas se ajustan solas; las que apuntaban a lo eliminado
  muestran `#REF!`. Se puede deshacer.
- **Hojas**: las pestañas de abajo. El botón **+** agrega una hoja y el doble clic la
  renombra. Ctrl+RePág y Ctrl+AvPág pasan de una hoja a otra. Agregar, renombrar
  y eliminar una hoja se puede deshacer con Ctrl+Z.
- **Datos → Ordenar**: ordena el rango elegido por la columna de la celda activa. Si no
  hay rango, ordena toda la tabla. Si la primera fila tiene títulos, se respeta.

### Buscar y reemplazar
**Editar → Buscar** (Ctrl+F; siguiente con F3, anterior con Shift+F3) y
**Reemplazar** (Ctrl+H). Se busca lo que se ve en la celda (por ejemplo `$12`).
Con *Buscar en las fórmulas* se busca lo escrito (`=SUMA(B2:B9)`). Sin esa
casilla, al reemplazar no se tocan las celdas con fórmula. Otras opciones:
distinguir mayúsculas, celda entera y todas las hojas. *Todos* reemplaza de una
vez, dice cuántos cambios hizo y se deshace con Ctrl+Z.

### Gráficos
Elige un rango (por ejemplo, meses en la primera columna y ventas en las
siguientes, con títulos en la primera fila) y usa **Datos → Gráfico del rango**
(F11). Sin rango, se grafica toda la tabla. En la ventana del gráfico se elige
barras, líneas o pastel, se cambia el título y se guarda como PNG o PDF.

### Archivos de Excel
Los `.xlsx` se abren con sus hojas, fórmulas, formatos de número, negrita,
anchos de columna y celdas combinadas. Si una fórmula usa una función que este programa no tiene,
se conserva el último valor que calculó Excel y se avisa al abrir. Para guardar,
usa ODS (o CSV): Excel abre ODS sin problema.

## Mis Presentaciones

- **Diapositiva → Nueva** (Ctrl+M): elige la plantilla (título; título y
  viñetas; título e imagen; dos columnas; vacía). También Duplicar, Eliminar y
  Mover arriba o abajo.
- Haz clic en un cuadro para elegirlo. Arrástralo para moverlo, o usa las flechas (con
  Shift el paso es más largo). Se agranda o achica desde el cuadradito de su
  esquina. Doble clic o Enter para escribir en él; Esc para terminar.
- **Formato**: letra más grande o más chica (Ctrl+] y Ctrl+[), viñetas,
  centrar y **Color de letra**. **Diapositiva → Color de fondo** pinta esta
  diapositiva o todas.
- **Negrita, cursiva y subrayado** (Ctrl+B, Ctrl+I, Ctrl+U): mientras escribes
  en un cuadro, se aplican a lo que elijas o, sin nada elegido, a lo que escribas
  después. Con el cuadro solo elegido (sin escribir en él), a todo su texto.
- **Diapositiva → Tema**: Blanco, Azul marino, Pizarra, Bosque, Papel o Alto
  contraste. Cambia el fondo, el color de los títulos y el del resto del texto
  en todas las diapositivas. Las diapositivas nuevas toman los colores de la actual.
- **Reordenar**: arrastra una miniatura a otro lugar de la lista.
- **Notas del orador**: el cuadro de abajo. Se guardan con la presentación y no
  se ven al presentar.
- **Insertar → Imagen** (Ctrl+Shift+I): PNG, JPEG, GIF o BMP. Las fotos grandes se
  reducen a 1366×768 al insertarlas. Así la presentación no ocupa cientos de MB
  y se mueve rápido. Las fotos se guardan en JPEG; las capturas de pantalla y las
  imágenes con transparencia, en PNG.
- **Abrir PowerPoint (PPTX)**: se traen las diapositivas con sus textos, viñetas
  e imágenes. Las tablas, los gráficos y las formas no se importan (el programa
  avisa cuántos). Para guardar se usa ODP, que PowerPoint también abre.
- **Presentación → Desde el principio** (F5) o desde la diapositiva actual
  (Shift+F5). Para avanzar: flecha derecha, espacio, Enter o clic. Para
  retroceder: flecha izquierda o clic derecho. Esc termina. Con un proyector o
  un segundo monitor conectado, la presentación se muestra en la pantalla donde
  no está el editor.

## Límites conocidos

- Mi Texto no tiene imágenes dentro del texto. El interlineado es
  sencillo, 1,5 o doble, y la sangría de 1,25 o 2,5 cm o de primera línea: otras
  medidas de un ODT o DOCX se redondean a la más cercana al abrirlo.
- Las tablas de Mi Texto son simples: las columnas tienen el mismo ancho y cada
  celda es un solo párrafo. Al abrir un ODT o un DOCX, una celda con varios
  párrafos los junta en uno, una celda combinada a lo ancho deja celdas vacías
  a su lado y una tabla dentro de otra se aplana. Una tabla necesita al menos
  dos columnas: si se le quita la penúltima, sus filas quedan como párrafos.
- No se abren archivos de más de 256 MB, ni documentos cuyo contenido
  descomprimido pase de 64 MB, ni imágenes de más de 24 megapíxeles: en un
  equipo con 2 GB colgarían la computadora. Un archivo dañado no cierra el
  programa: se avisa qué parte está mal.
- El PDF usa las letras que trae todo lector de PDF (Helvetica, Times y
  Courier), así que es liviano y se ve igual en cualquier lado. Pero solo
  tienen los caracteres de los idiomas de Europa occidental: tildes, ñ, ¿, ¡,
  «», comillas tipográficas, rayas, €, viñetas. Otros símbolos (✓, chino,
  emoji) salen como «?» en el PDF; en pantalla y en el archivo se conservan.
- La hoja tiene 65 536 filas × 1 024 columnas. Un archivo más grande se abre
  hasta ese límite y avisa de lo que se pierde.
- De los archivos de Office y LibreOffice se conserva lo que estos programas
  saben hacer. Lo demás (gráficos, comentarios, animaciones) se pierde al
  guardar.

## Instalar

En Linux, en una terminal:
`curl -fsSL https://raw.githubusercontent.com/AlejandroDevas/Ofimatica/main/instalar.sh | sh`.
En Windows, el instalador de la
[última versión](https://github.com/AlejandroDevas/Ofimatica/releases/latest).
Hay también `.deb`, `.tar.gz` y `.zip` portables (ver el README).

En Arch Linux, desde el código: `cd packaging && makepkg -si`.
En cualquier otra distribución, desde el código: `make && sudo make install`.
Se necesitan FLTK 1.4 y zlib.

Para equipos viejos conviene compilar antes un FLTK propio, sin pango ni cairo:
`scripts/fltk_ligero.sh` (lo descarga, lo compila en `terceros/fltk` y el
Makefile lo usa solo; después `make clean && make`). Los programas arrancan
casi un 35 % más rápido y usan unos 8 MB menos, y no dependen de pango, cairo
ni glib.
