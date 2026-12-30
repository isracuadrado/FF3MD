#!/usr/bin/env python3
"""Exporta mapas JSON (metatiles 16x16) a tablas C estaticas para SGDK."""
import argparse
import json
import pathlib
import re

# Flags de metatile compartidos con src/map/map_engine.h
MT_FLAG_SOLID = 0x01
MT_FLAG_ENCOUNTER = 0x02
MT_FLAG_TRIGGER = 0x04
MT_FLAG_WATER = 0x08

FLAG_MAP = {
    "solid": MT_FLAG_SOLID,
    "encounter": MT_FLAG_ENCOUNTER,
    "trigger": MT_FLAG_TRIGGER,
    "water": MT_FLAG_WATER,
}


def sanitize_ident(name: str) -> str:
    clean = re.sub(r"[^a-zA-Z0-9_]", "_", name).lower()
    if not clean or clean[0].isdigit():
        clean = "map_" + clean
    return clean


def flags_to_int(flags: list[str] | int) -> int:
    if isinstance(flags, int):
        return flags & 0xFF
    mask = 0
    for f in flags:
        if f not in FLAG_MAP:
            raise ValueError(f"Flag de metatile desconocido: {f!r}")
        mask |= FLAG_MAP[f]
    return mask


def format_u16_array(values: list[int], per_line: int = 16) -> str:
    lines = []
    for i in range(0, len(values), per_line):
        chunk = ", ".join(f"{v:3d}U" for v in values[i : i + per_line])
        lines.append(f"    {chunk},")
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser(description="Exporta mapas JSON 16x16 a C/H para SGDK.")
    parser.add_argument("--input", default="assets_raw/maps/village_demo.json")
    parser.add_argument("--out-h", default="src/map/map_data_gen.h")
    parser.add_argument("--out-c", default="src/map/map_data_gen.c")
    parser.add_argument("--report", default="reports/map_audit.json")
    args = parser.parse_args()

    in_path = pathlib.Path(args.input)
    out_h = pathlib.Path(args.out_h)
    out_c = pathlib.Path(args.out_c)
    report_path = pathlib.Path(args.report)

    data = json.loads(in_path.read_text(encoding="utf-8"))
    ident = sanitize_ident(data["id"])
    width = int(data["width"])
    height = int(data["height"])
    metatiles = data["metatiles"]
    grid: list[int] = [int(v) for v in data["cells"]]
    triggers: list[dict] = data.get("triggers", [])

    if width <= 0 or height <= 0:
        raise ValueError("Dimensiones de mapa invalidas.")
    if len(grid) != width * height:
        raise ValueError(f"cells tiene {len(grid)} entradas, se esperaban {width * height}.")
    if not metatiles or len(metatiles) > 256:
        raise ValueError("El diccionario de metatiles debe tener entre 1 y 256 entradas.")

    for idx, val in enumerate(grid):
        if val < 0 or val >= len(metatiles):
            raise ValueError(f"Celda {idx} usa metatile fuera de rango: {val}")

    warnings: list[str] = []
    if width < 20 or height < 14:
        warnings.append(
            f"Mapa {width}x{height} menor que el viewport 20x14 metatiles (320x224 px)."
        )

    out_h.parent.mkdir(parents=True, exist_ok=True)
    out_c.parent.mkdir(parents=True, exist_ok=True)
    report_path.parent.mkdir(parents=True, exist_ok=True)

    header = f"""#ifndef FF6MD_MAP_DATA_GEN_H
#define FF6MD_MAP_DATA_GEN_H

#include <genesis.h>

#define MT_FLAG_SOLID     0x01U
#define MT_FLAG_ENCOUNTER 0x02U
#define MT_FLAG_TRIGGER   0x04U
#define MT_FLAG_WATER     0x08U

typedef struct
{{
    u16 tiles[4];   /* Indices de tiles 8x8: [TL, TR, BL, BR] */
    u8  palette;    /* Subpaleta CRAM (0..3) */
    u8  flags;      /* Bitmask MT_FLAG_* */
}} MetatileDef;

typedef struct
{{
    u16 x;          /* Coordenada en metatiles 16x16 */
    u16 y;
    u16 eventId;    /* Id de evento o dialogo */
    u8  kind;       /* 0 = dialogo/cartel, 1 = puerta, 2 = batalla */
    u8  reserved;
}} MapTrigger;

typedef struct
{{
    const char        *id;
    u16                width;       /* Ancho en metatiles 16x16 */
    u16                height;      /* Alto en metatiles 16x16 */
    u16                spawnX;
    u16                spawnY;
    u16                metatileCount;
    const MetatileDef *metatiles;
    const u8          *cells;
    u16                triggerCount;
    const MapTrigger  *triggers;
}} MapAsset;

extern const MapAsset g_{ident};

#endif /* FF6MD_MAP_DATA_GEN_H */
"""

    mt_entries = []
    for mt in metatiles:
        t = [int(x) for x in mt["tiles"]]
        if len(t) != 4:
            raise ValueError(f"Metatile {mt} debe definir exactamente 4 tiles [TL,TR,BL,BR].")
        pal = int(mt.get("palette", 1))
        flg = flags_to_int(mt.get("flags", []))
        mt_entries.append(
            f"    {{ {{ {t[0]:3d}U, {t[1]:3d}U, {t[2]:3d}U, {t[3]:3d}U }}, {pal}U, 0x{flg:02X}U }},"
        )

    trig_entries = []
    for tr in triggers:
        trig_entries.append(
            f"    {{ {int(tr['x']):2d}U, {int(tr['y']):2d}U, {int(tr['event_id']):3d}U, {int(tr['kind'])}U, 0U }},"
        )
    if not trig_entries:
        trig_entries.append("    {  0U,  0U,   0U, 0U, 0U },")

    cell_lines = []
    for y in range(height):
        row = ", ".join(f"{grid[y * width + x]:2d}U" for x in range(width))
        cell_lines.append(f"    {row},")

    spawn = data.get("spawn", {"x": 2, "y": 2})

    source = f"""/* Generado automaticamente por tools/map_export.py desde {in_path.as_posix()}. */
#include "map_data_gen.h"

static const MetatileDef s_{ident}_metatiles[{len(metatiles)}] =
{{
{chr(10).join(mt_entries)}
}};

static const u8 s_{ident}_cells[{width * height}] =
{{
{chr(10).join(cell_lines)}
}};

static const MapTrigger s_{ident}_triggers[{max(1, len(triggers))}] =
{{
{chr(10).join(trig_entries)}
}};

const MapAsset g_{ident} =
{{
    "{ident}",
    {width}U,
    {height}U,
    {int(spawn['x'])}U,
    {int(spawn['y'])}U,
    {len(metatiles)}U,
    s_{ident}_metatiles,
    s_{ident}_cells,
    {len(triggers)}U,
    s_{ident}_triggers
}};
"""

    out_h.write_text(header, encoding="utf-8", newline="\n")
    out_c.write_text(source, encoding="utf-8", newline="\n")

    # Estimacion aproximada en ROM (sin padding): metatiles (10 B) + cells (1 B) + triggers (8 B)
    rom_bytes_est = len(metatiles) * 10 + len(grid) + max(1, len(triggers)) * 8
    audit = {
        "source": in_path.as_posix(),
        "id": ident,
        "width_metatiles": width,
        "height_metatiles": height,
        "width_pixels": width * 16,
        "height_pixels": height * 16,
        "metatile_count": len(metatiles),
        "trigger_count": len(triggers),
        "estimated_rom_bytes": rom_bytes_est,
        "warnings": warnings,
    }
    report_path.write_text(json.dumps(audit, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(f"OK: exported {ident} ({width}x{height} metatiles, ~{rom_bytes_est} bytes)")


if __name__ == "__main__":
    main()
