# Mi Ofimática

Procesador de texto, hoja de cálculo y presentaciones para **computadoras viejas**.
Cada programa abre en menos de un segundo y usa unos 13 MB de memoria, incluso en
una laptop de 2011 con un AMD C-60 y 2 GB de RAM.

Abre y guarda los formatos de LibreOffice (ODT, ODS, ODP), abre los de Microsoft
Office (DOCX, XLSX, PPTX) y exporta a PDF. Funciona en Linux y en Windows, en PC y
en ARM.

<p align="center">
  <img src="docs/img/lanzador.png" width="300" alt="Pantalla de inicio">
  <img src="docs/img/texto.png" width="480" alt="Mi Texto con el corrector ortográfico">
</p>
<p align="center">
  <img src="docs/img/calc.png" width="440" alt="Mi Hoja de Cálculo">
  <img src="docs/img/presenta.png" width="440" alt="Mis Presentaciones">
</p>

## Instalar

### Linux (cualquier distribución)

Abre una terminal y pega:

```bash
curl -fsSL https://raw.githubusercontent.com/AlejandroDevas/Ofimatica/main/instalar.sh | sh
```

Queda en el menú de aplicaciones, en *Oficina*. No pide contraseña: se instala
solo para tu usuario. Con `sudo` delante de `sh` se instala para todos.

Otras formas:

- **Debian, Ubuntu, Linux Mint y derivadas**: baja el `.deb` de la
  [última versión](https://github.com/AlejandroDevas/Ofimatica/releases/latest)
  y ábrelo con doble clic, o `sudo apt install ./mi-ofimatica_*.deb`.
- **Sin internet en el equipo**: baja el `.tar.gz` en otra computadora, cópialo,
  descomprímelo y corre `./instalar.sh` adentro de la carpeta.
- **Arch Linux**: `cd packaging && makepkg -si` desde el código.

Los paquetes sirven para PC (x86-64) y ARM de 64 bits (Raspberry Pi 4 y 5,
Chromebooks con Linux) y para distribuciones de 2020 en adelante.

Para quitarlo: `~/.local/opt/mi-ofimatica/instalar.sh --desinstalar`.

### Windows 10 y 11

Baja el instalador `mi-ofimatica-…-windows-x64.exe` de la
[última versión](https://github.com/AlejandroDevas/Ofimatica/releases/latest) y
ábrelo. No pide permisos de administrador. Queda en el menú Inicio, con
corrector ortográfico en español, y aparece en *Abrir con* para los documentos.

¿No quieres instalar nada? Baja el `.zip`, descomprímelo y abre
`mi_ofimatica.exe`. También hay versión para Windows en ARM (`arm64`).

> Windows puede avisar que el programa «no es reconocido» porque no está
> firmado. Elige *Más información* → *Ejecutar de todas formas*.

### Corrector ortográfico en Linux

Usa Hunspell, si está instalado:
`sudo apt install hunspell-es` (Debian/Ubuntu),
`sudo dnf install hunspell-es` (Fedora) o
`sudo pacman -S hunspell hunspell-es_any` (Arch).

## Qué hace

| Programa | Para | Formatos |
|---|---|---|
| **Mi Texto** | Cartas, tareas, informes | ODT, Markdown, texto; abre DOCX |
| **Mi Hoja de Cálculo** | Cuentas, listas, presupuestos | ODS, CSV; abre XLSX |
| **Mis Presentaciones** | Diapositivas para exponer | ODP; abre PPTX |

Negrita, cursiva, títulos y listas; 35 funciones de hoja de cálculo (con nombres en español e inglés),
gráficos, combinar celdas y fijar la primera fila; temas y notas del orador en
las presentaciones; buscar y reemplazar; deshacer; autoguardado cada minuto;
exportar a PDF e imprimir; tamaño de la interfaz y alto contraste. Ver el
[manual](docs/manual.md).

## Compilar

Se necesitan un compilador de C++17, FLTK 1.4, zlib y libjpeg.

```bash
make            # los cuatro programas
make test       # las pruebas (no necesitan pantalla)
sudo make install
```

En equipos viejos conviene usar un FLTK sin pango ni cairo (arranca un 35 % más
rápido y usa 8 MB menos): `scripts/fltk_ligero.sh` y después `make clean && make`.

En Windows se compila con [MSYS2](https://www.msys2.org) (UCRT64):
`pacman -S make mingw-w64-ucrt-x86_64-{gcc,fltk,libjpeg-turbo,zlib}` y `make`.

Más detalles: [rendimiento medido](docs/rendimiento.md) y
[lista de mejoras](docs/mejoras.md).

## Licencia

[GPL-3.0](LICENSE). Usa [FLTK](https://www.fltk.org) (LGPL con excepción para
enlace estático). Los paquetes de Windows incluyen Hunspell y los diccionarios
de español de [LibreOffice](https://github.com/LibreOffice/dictionaries/tree/master/es)
(GPL/LGPL/MPL).
