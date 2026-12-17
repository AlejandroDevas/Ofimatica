#!/bin/sh
# Instala Mi Ofimática en Linux (cualquier distribución, PC o ARM).
#
#   curl -fsSL https://raw.githubusercontent.com/AlejandroDevas/Ofimatica/main/instalar.sh | sh
#
# Sin sudo se instala solo para tu usuario (~/.local); con sudo, para todos (/opt).
# Desde la carpeta del .tar.gz descomprimido: ./instalar.sh
# Para quitarlo: instalar.sh --desinstalar  (con sudo si se instaló con sudo)
set -eu

REPO=AlejandroDevas/Ofimatica
PROGRAMAS="mi_ofimatica mi_ofimatica_texto mi_ofimatica_calc mi_ofimatica_presenta"

if [ "$(id -u)" = 0 ]; then
    DESTINO=/opt/mi-ofimatica; BIN=/usr/local/bin; COMPARTIDO=/usr/share
else
    DESTINO="$HOME/.local/opt/mi-ofimatica"; BIN="$HOME/.local/bin"; COMPARTIDO="${XDG_DATA_HOME:-$HOME/.local/share}"
fi
APPS="$COMPARTIDO/applications"
ICONOS="$COMPARTIDO/icons/hicolor/scalable/apps"

refrescar() {
    command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q "$APPS" 2>/dev/null || true
    command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -q -t "$COMPARTIDO/icons/hicolor" 2>/dev/null || true
}

if [ "${1:-}" = "--desinstalar" ]; then
    for p in $PROGRAMAS; do rm -f "$BIN/$p"; done
    rm -f "$APPS"/mi-ofimatica*.desktop "$ICONOS"/mi-ofimatica*.svg
    rm -rf "$DESTINO"
    refrescar
    echo "Mi Ofimática se quitó. Tus documentos y tu configuración (~/.config/mi_ofimatica) siguen ahí."
    exit 0
fi

case "$(uname -s)" in
    Linux) ;;
    *) echo "Este instalador es para Linux. Para Windows, baja el instalador de"
       echo "https://github.com/$REPO/releases/latest"; exit 1;;
esac
ARQ=$(uname -m)
case "$ARQ" in
    x86_64|amd64) ARQ=x86_64;;
    aarch64|arm64) ARQ=aarch64;;
    *) echo "No hay paquete listo para $ARQ. Se puede compilar desde el código:"
       echo "https://github.com/$REPO#compilar"; exit 1;;
esac

# ¿Corre desde un paquete ya descomprimido o hay que bajarlo?
AQUI=$(cd "$(dirname "$0")" 2>/dev/null && pwd || echo "")
TEMPORAL=""
if [ -n "$AQUI" ] && [ -x "$AQUI/bin/mi_ofimatica" ] && [ -f "$AQUI/VERSION" ]; then
    ORIGEN="$AQUI"
else
    TEMPORAL=$(mktemp -d)
    trap 'rm -rf "$TEMPORAL"' EXIT
    URL="https://github.com/$REPO/releases/latest/download/mi-ofimatica-linux-$ARQ.tar.gz"
    echo "Bajando $URL"
    if command -v curl >/dev/null 2>&1; then curl -fL --progress-bar -o "$TEMPORAL/p.tar.gz" "$URL"
    elif command -v wget >/dev/null 2>&1; then wget -q --show-progress -O "$TEMPORAL/p.tar.gz" "$URL"
    else echo "Hace falta curl o wget para bajarlo."; exit 1; fi
    tar xzf "$TEMPORAL/p.tar.gz" -C "$TEMPORAL"
    ORIGEN="$TEMPORAL/mi-ofimatica"
fi

echo "Instalando Mi Ofimática $(cat "$ORIGEN/VERSION") en $DESTINO"
rm -rf "$DESTINO"
mkdir -p "$DESTINO" "$BIN" "$APPS" "$ICONOS"
cp -r "$ORIGEN/bin" "$ORIGEN/share" "$ORIGEN/VERSION" "$ORIGEN/instalar.sh" "$DESTINO/"
for p in $PROGRAMAS; do ln -sf "$DESTINO/bin/$p" "$BIN/$p"; done
# Los accesos del menú con la ruta completa (~/.local/bin no siempre está en el PATH del escritorio)
for d in "$DESTINO"/share/applications/*.desktop; do
    sed "s|^Exec=\([a-z_]*\)|Exec=$DESTINO/bin/\1|" "$d" > "$APPS/$(basename "$d")"
done
cp "$DESTINO"/share/icons/hicolor/scalable/apps/*.svg "$ICONOS/"
refrescar

# ¿Falta alguna biblioteca del escritorio?
FALTAN=$(ldd "$DESTINO/bin/mi_ofimatica_texto" 2>/dev/null | sed -n 's/^[[:space:]]*\([^ ]*\) => not found.*/\1/p' | tr '\n' ' ')
if [ -n "$FALTAN" ]; then
    echo
    echo "Faltan estas bibliotecas del sistema: $FALTAN"
    if command -v apt-get >/dev/null 2>&1; then echo "  sudo apt install libxft2 libxinerama1 libxcursor1 libfontconfig1"
    elif command -v dnf >/dev/null 2>&1; then echo "  sudo dnf install libXft libXinerama libXcursor fontconfig"
    elif command -v pacman >/dev/null 2>&1; then echo "  sudo pacman -S libxft libxinerama libxcursor fontconfig"
    elif command -v zypper >/dev/null 2>&1; then echo "  sudo zypper install libXft2 libXinerama1 libXcursor1 fontconfig"
    fi
fi

echo
echo "Listo. Está en el menú (Oficina) como Mi Ofimática, Mi Texto, Mi Hoja de Cálculo y Mis Presentaciones."
case ":$PATH:" in *":$BIN:"*) ;; *) echo "Para abrirlo desde la terminal, agrega $BIN a tu PATH.";; esac
if ! ls /usr/share/hunspell/es_* >/dev/null 2>&1 && ! ls /usr/share/myspell/dicts/es_* >/dev/null 2>&1; then
    echo "Para el corrector ortográfico, instala Hunspell en español (por ejemplo: sudo apt install hunspell-es)."
fi
