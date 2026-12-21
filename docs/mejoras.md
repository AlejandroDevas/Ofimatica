# Mejoras posibles

Análisis hecho al terminar las fases 0 a 5 de `PLAN.md` (diciembre de 2026).

## Estado

- Unas 10 000 líneas de C++: hoja de cálculo 4 363, texto 2 208, común 1 751,
  presentaciones 1 583, lanzador 165; pruebas 935 (48 pruebas).
- En la ASUS (AMD C-60), cada programa arranca en 90–190 ms y usa unos 20 MB.
- Puntos fuertes: modelo separado de FLTK (se prueba sin pantalla), un solo
  `GestorArchivo` para los tres programas, y solo dos dependencias: FLTK y zlib.
- Puntos débiles:
  - La compatibilidad con LibreOffice y Office no está verificada.
  - El texto está limitado por `Fl_Text_Display`.
  - A la hoja le faltan operaciones básicas.

## Prioridad alta

- [x] 1. Probar los archivos con LibreOffice en las dos direcciones: en cada push,
  la integración continua (`scripts/validar_libreoffice.sh`) pasa un ODT, un ODS
  y un ODP nuestros por LibreOffice (ODF, DOCX/XLSX/PPTX y PDF) y los vuelve a
  leer. Encontró dos errores, ya corregidos: títulos de DOCX leídos como listas
  y notas del orador perdidas. Falta: probar con Microsoft Office de verdad.
- [x] 2. Hoja: insertar y eliminar filas y columnas, moviendo las referencias.
- [x] 3. Hoja: más funciones:
  - BUSCARV y SI.ERROR;
  - fechas: FECHA, AHORA, DIA, MES, AÑO;
  - texto: IZQUIERDA, DERECHA, EXTRAE, ESPACIOS;
  - números: REDONDEAR.MAS y REDONDEAR.MENOS.
- [x] 4. Lectores a prueba de archivos dañados: límite al descomprimir (contra
  bombas ZIP) y pruebas con archivos corruptos o truncados.
- [x] 5. Buscar y reemplazar en la hoja de cálculo (Ctrl+F, Ctrl+H).

## Prioridad media

- [x] 6. Hoja: indexar `depRangos_` por bloques de filas. Hoy cada cambio
  recorre la lista completa de rangos.
- [x] 7. Hoja: al renombrar una hoja, reescribir las fórmulas desde su árbol
  compilado, en lugar de reemplazar texto.
- [x] 8. Hoja: bordes, colores de fondo y de letra (en ODS de ida y vuelta y
  leídos de XLSX), fijar la primera fila y combinar celdas (cada celda dibuja
  su parte de la combinada; ODS de ida y vuelta, leídas de XLSX, impresas y
  validadas con LibreOffice). La fila fija es de cada hoja y se guarda en ODS
  (settings.xml, como LibreOffice) y se lee de XLSX.
- [x] 9. Arranque: se investigó. Los 65 536 filas cuestan 15 ms; el resto es
  cargar bibliotecas (~70 ms) y la primera fuente de Xft/fontconfig (~70 ms),
  igual en los cuatro programas. La medición anterior no esperaba al primer
  dibujo: el arranque real es de unos 280 ms (250 ms con `make estatico`).
  Después se recompiló FLTK sin pango ni cairo (`scripts/fltk_ligero.sh`):
  en la ASUS el arranque bajó a 170–205 ms y la memoria de ~20 a ~13 MB. Como
  FLTK sin pango no sabe hacer PDF, el PDF ahora es propio (`comun/pdf.cpp`).
- [x] 10. Presentaciones: color de fondo por diapositiva (o para todas), color
  de letra por cuadro, notas del orador (ODP y PPTX) y reordenar arrastrando las
  miniaturas. También temas de color y negrita, cursiva y subrayado por partes
  dentro de un cuadro (ODP de ida y vuelta, leídos de PPTX, validados con
  LibreOffice).
- [x] 11. Presentaciones: importar PPTX (solo lectura): orden de diapositivas,
  cuadros de texto con su posición (también heredada del diseño y del patrón),
  tamaño, negrita, centrado y viñetas; grupos; imágenes PNG/JPEG (reducidas).
  Tablas, gráficos y formas se omiten con un aviso.
- [x] 12. Guardar las fotos reducidas en JPEG con libjpeg (hoy en PNG, que pesa de 3 a 5 veces más).
- [x] 13. Probar en la ASUS el pegado de calc a texto (con `xclip`). Probado: copiar un rango en calc deja TSV con los valores calculados en el portapapeles, y texto lo pega con las columnas alineadas (celdas vacías, comillas y acentos incluidos).

## Prioridad baja

- [x] 14. Texto: widget propio de párrafos (`src/texto/area_texto.cpp`, 21-dic): alineación,
  títulos de su tamaño, sangría colgante en listas y columna del ancho de la hoja.
  Interlineado (1, 1,5, 2) y sangría (primera línea, 1,25 y 2,5 cm) hechos el mismo día.
  Tablas simples hechas el mismo día (§15 del análisis). Faltan las imágenes.
- [ ] 15. Portabilidad: `make estatico` en Debian estable o AppImage; íconos PNG de 48 y 64 px.
- [x] 16. Integración continua en GitHub Actions (Arch): compila, `make test`,
  `make asan` y la validación con LibreOffice en cada push.
- [x] 17. Accesibilidad: tamaño de la interfaz del 100 al 200 % (la escala de
  FLTK 1.4, que agranda todo junto) y contraste alto con fondo blanco o negro,
  desde Archivo → Accesibilidad o el lanzador; se guarda en config.ini.
- [x] 18. Corrector con Hunspell: la separación de palabras y la carga del
  diccionario pasaron a `corrector.cpp` (sin FLTK) con pruebas; la integración
  continua instala `hunspell hunspell-es_any` y las corre con el diccionario de
  verdad. Se corrigió que ¿ ¡ « » — y las comillas tipográficas quedaran
  pegadas a la palabra. Probado también en la ASUS con `hunspell-es_mx`:
  subraya al abrir (hoy Shift+F7; F7 abre la revisión palabra por palabra) y al escribir, y coincide con `hunspell -l` (que
  también rechaza palabras que faltan en el diccionario, como «rarísima»).
