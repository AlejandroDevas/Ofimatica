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

- [ ] 1. Probar los archivos en LibreOffice y en Office en las dos direcciones,
  con archivos reales en `tests/datos/` y en las pruebas.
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

- [ ] 6. Hoja: indexar `depRangos_` por bloques de filas. Hoy cada cambio
  recorre la lista completa de rangos.
- [ ] 7. Hoja: al renombrar una hoja, reescribir las fórmulas desde su árbol
  compilado, en lugar de reemplazar texto.
- [ ] 8. Hoja: bordes, colores, combinar celdas y fijar la primera fila (también en ODS y XLSX).
- [ ] 9. Hoja: arranque más rápido (hoy 186 ms, por preparar las 65 536 filas).
- [ ] 10. Presentaciones: colores y fondo por diapositiva, temas, notas del
  orador, reordenar miniaturas arrastrando, varios estilos en un mismo cuadro.
- [ ] 11. Presentaciones: importar PPTX (solo lectura).
- [ ] 12. Guardar las fotos reducidas en JPEG con libjpeg (hoy en PNG, que pesa de 3 a 5 veces más).
- [ ] 13. Probar en la ASUS el pegado de calc a texto (con `xclip`).

## Prioridad baja

- [ ] 14. Texto: widget propio de párrafos (distinto alto de línea, tablas, imágenes).
- [ ] 15. Portabilidad: `make estatico` en Debian estable o AppImage; íconos PNG de 48 y 64 px.
- [ ] 16. Integración continua (`make test` en cada commit) cuando exista el repositorio remoto.
- [ ] 17. Accesibilidad: tamaño de letra de los menús y tema de alto contraste.
- [ ] 18. Probar el corrector con Hunspell instalado (`hunspell hunspell-es_any`).
