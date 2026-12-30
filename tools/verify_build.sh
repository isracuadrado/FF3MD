#!/usr/bin/env bash
# Verifica guardrails QA, referencias en res/, entorno SGDK, compilacion y `make check`.
# Uso:
#   ./tools/verify_build.sh           # QA estatico + compilacion SGDK + make check
#   ./tools/verify_build.sh --qa-only # Solo QA estatico y referencias res/
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_ROOT"

QA_ONLY=0
if [[ "${1:-}" == "--qa-only" ]]; then
  QA_ONLY=1
fi

echo "=== FF6-MD Homebrew — Verificacion QA y compilacion ==="

# ---------------------------------------------------------------------------
# A. Guardrails estaticos de codigo C/H y referencias en res/
# ---------------------------------------------------------------------------
echo "--- [QA] Comprobando guardrails en src/ ---"
if command -v python3 >/dev/null 2>&1; then
  python3 - <<'PY'
import pathlib, re, sys

malloc_hits = []
spr_hits = []
comment_re = re.compile(r"/\*[\s\S]*?\*/|//.*")
malloc_re = re.compile(r"\b(malloc|calloc|realloc|free)\s*\(")
spr_re = re.compile(r"\bSPR_update\s*\(")

for p in sorted(pathlib.Path("src").rglob("*")):
    if p.suffix not in {".c", ".h"}:
        continue
    code = comment_re.sub("", p.read_text(encoding="utf-8"))
    if malloc_re.search(code):
        malloc_hits.append(str(p))
    spr_hits.extend([str(p)] * len(spr_re.findall(code)))

if malloc_hits:
    print(f"[ERROR] Asignacion dinamica encontrada en: {', '.join(malloc_hits)}", file=sys.stderr)
    sys.exit(1)
if len(spr_hits) != 1:
    print(f"[ERROR] Se esperaba exactamente 1 llamada a SPR_update() en src/ (encontradas: {len(spr_hits)}: {spr_hits})", file=sys.stderr)
    sys.exit(1)
print("[OK] 0 llamadas a malloc/calloc/realloc/free en src/")
print(f"[OK] Exactamente 1 llamada a SPR_update() en src/ ({spr_hits[0]})")
PY
else
  if grep -rnE '\b(malloc|calloc|realloc|free)\s*\(' src/ --include='*.c' >/dev/null 2>&1; then
    echo "[ERROR] Se encontro asignacion dinamica (malloc/calloc/realloc/free) en src/." >&2
    exit 1
  fi
  echo "[WARN] python3 no disponible; verificacion SPR_update() omitida para evitar falsos positivos en comentarios."
fi

echo "--- [QA] Comprobando referencias de archivos en res/*.res ---"
MISSING_RES=0
shopt -s nullglob
for resfile in res/*.res; do
  while IFS= read -r line; do
    # Ignora comentarios
    [[ "$line" =~ ^[[:space:]]*// ]] && continue
    if [[ "$line" =~ \"([^\"]+)\" ]]; then
      rel_asset="${BASH_REMATCH[1]}"
      resolved="res/$rel_asset"
      if [[ ! -f "$resolved" ]]; then
        echo "[ERROR] Referencia rota en $resfile -> $rel_asset ($resolved no existe)" >&2
        MISSING_RES=$((MISSING_RES + 1))
      fi
    fi
  done < "$resfile"
done
shopt -u nullglob

if [[ "$MISSING_RES" -gt 0 ]]; then
  echo "[ERROR] Total de referencias rotas en res/: $MISSING_RES" >&2
  exit 1
fi
echo "[OK] Todas las referencias de res/*.res existen en disco"

for rep in reports/palette_audit.json reports/audio_audit.json reports/map_audit.json; do
  if [[ -f "$rep" ]]; then
    echo "[OK] Informe presente: $rep"
  else
    echo "[WARN] Informe faltante: $rep"
  fi
done

if [[ "$QA_ONLY" -eq 1 ]]; then
  echo "=== QA estatico completado (--qa-only) ==="
  exit 0
fi

# ---------------------------------------------------------------------------
# B. Entorno SGDK y compilacion limpia
# ---------------------------------------------------------------------------
GDK_DIR="${GDK:-${GDK_WIN:-}}"
if [[ -z "$GDK_DIR" ]]; then
  echo "[ERROR] Ni GDK ni GDK_WIN estan definidas." >&2
  echo "        Exporta GDK apuntando a la raiz de tu instalacion SGDK." >&2
  echo "        Ejemplo: export GDK=/opt/sgdk   (o /c/sgdk en Git Bash/MSYS2)" >&2
  exit 1
fi

GDK_DIR="${GDK_DIR//\\//}"
GDK_DIR="${GDK_DIR%/}"
export GDK="$GDK_DIR"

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

if [[ -d "$GDK/bin" ]]; then
  export PATH="$GDK/bin:$PATH"
fi

if ! command -v make >/dev/null 2>&1; then
  echo "[ERROR] No se encontro 'make' en PATH (ni en $GDK/bin)." >&2
  exit 1
fi

if command -v m68k-elf-gcc >/dev/null 2>&1; then
  CC_BIN="$(command -v m68k-elf-gcc)"
elif [[ -x "$GDK/bin/gcc.exe" || -x "$GDK/bin/gcc" ]]; then
  CC_BIN="$(command -v gcc)"
else
  echo "[ERROR] No se encontro 'm68k-elf-gcc' en PATH ni 'gcc' en $GDK/bin." >&2
  exit 1
fi

if ! command -v java >/dev/null 2>&1; then
  echo "[ERROR] No se encontro 'java' en PATH (requerido por rescomp.jar de SGDK)." >&2
  exit 1
fi

echo "[OK] Proyecto:     $PROJECT_ROOT"
echo "[OK] GDK:          $GDK"
echo "[OK] makefile.gen: $GDK_MK"
echo "[OK] make:         $(command -v make)"
echo "[OK] compilador:   $CC_BIN"
echo "[OK] java:         $(command -v java)"

echo "--- Ejecutando: make clean ---"
make clean

echo "--- Ejecutando: make release ---"
make release

echo "--- Ejecutando: make check ---"
make check

echo "=== Verificacion completada correctamente ==="
