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
