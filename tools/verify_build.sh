#!/usr/bin/env bash
# Verifica el entorno SGDK, compila el proyecto y ejecuta `make check`.
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_ROOT"

echo "=== FF6-MD Homebrew — Verificacion de compilacion (Fase 1) ==="

# 1. Localiza GDK (acepta GDK o GDK_WIN en entornos Windows/MSYS/Git Bash)
GDK_DIR="${GDK:-${GDK_WIN:-}}"
if [[ -z "$GDK_DIR" ]]; then
  echo "[ERROR] Ni GDK ni GDK_WIN estan definidas." >&2
  echo "        Exporta GDK apuntando a la raiz de tu instalacion SGDK." >&2
  echo "        Ejemplo: export GDK=/opt/sgdk   (o /c/sgdk en Git Bash/MSYS2)" >&2
  exit 1
fi

# Normaliza barras invertidas de Windows si vienen en GDK/GDK_WIN
GDK_DIR="${GDK_DIR//\\//}"
GDK_DIR="${GDK_DIR%/}"
export GDK="$GDK_DIR"

# 2. Localiza makefile.gen (prioriza $GDK/mk/makefile.gen)
if [[ -f "$GDK/mk/makefile.gen" ]]; then
  GDK_MK="$GDK/mk/makefile.gen"
elif [[ -f "$GDK/makefile.gen" ]]; then
  GDK_MK="$GDK/makefile.gen"
else
  echo "[ERROR] No se encontro makefile.gen en:" >&2
  echo "        - $GDK/mk/makefile.gen" >&2
  echo "        - $GDK/makefile.gen" >&2
  exit 1
fi

# 3. Asegura que $GDK/bin este en PATH si contiene herramientas de compilacion
if [[ -d "$GDK/bin" ]]; then
  export PATH="$GDK/bin:$PATH"
fi

if ! command -v make >/dev/null 2>&1; then
  echo "[ERROR] No se encontro 'make' en PATH (ni en $GDK/bin)." >&2
  exit 1
fi

if ! command -v m68k-elf-gcc >/dev/null 2>&1; then
  echo "[ERROR] No se encontro 'm68k-elf-gcc' en PATH (ni en $GDK/bin)." >&2
  exit 1
fi

echo "[OK] Proyecto:     $PROJECT_ROOT"
echo "[OK] GDK:          $GDK"
echo "[OK] makefile.gen: $GDK_MK"
echo "[OK] make:         $(command -v make)"
echo "[OK] m68k-elf-gcc: $(command -v m68k-elf-gcc)"

# 4. Compilacion limpia y verificacion de la ROM
echo "--- Ejecutando: make clean ---"
make clean

echo "--- Ejecutando: make release ---"
make release

echo "--- Ejecutando: make check ---"
make check

echo "=== Verificacion completada correctamente ==="
