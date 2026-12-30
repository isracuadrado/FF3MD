import argparse
import json
import pathlib
import re
import struct
import zlib

try:
    from PIL import Image  # type: ignore
except ImportError:
    Image = None

LEVELS = [0, 36, 73, 109, 146, 182, 219, 255]
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def nearest_level(v: int) -> int:
    return min(LEVELS, key=lambda x: abs(x - v))


def sanitize_res_name(stem: str) -> str:
    clean = re.sub(r"[^a-zA-Z0-9_]", "_", stem).lower()
    if not clean or clean[0].isdigit():
        clean = "spr_" + clean
    elif not clean.startswith("spr_"):
        clean = "spr_" + clean
    return clean


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def _unfilter_scanlines(raw: bytes, height: int, stride: int, bpp: int) -> bytearray:
    out = bytearray(height * stride)
    src = 0
    for y in range(height):
        flt = raw[src]
        src += 1
        row_start = y * stride
        prev_start = (y - 1) * stride
        for x in range(stride):
            val = raw[src + x]
            a = out[row_start + x - bpp] if x >= bpp else 0
            b = out[prev_start + x] if y > 0 else 0
            c = out[prev_start + x - bpp] if (y > 0 and x >= bpp) else 0
            if flt == 0:
                out[row_start + x] = val
            elif flt == 1:
                out[row_start + x] = (val + a) & 0xFF
            elif flt == 2:
                out[row_start + x] = (val + b) & 0xFF
            elif flt == 3:
                out[row_start + x] = (val + ((a + b) >> 1)) & 0xFF
            elif flt == 4:
                out[row_start + x] = (val + _paeth(a, b, c)) & 0xFF
            else:
                raise ValueError(f"Unsupported PNG filter type: {flt}")
        src += stride
    return out


def read_png_rgba(path: pathlib.Path) -> tuple[int, int, list[tuple[int, int, int, int]]]:
    """Read PNG into (width, height, list of RGBA tuples). Uses Pillow if available."""
    if Image is not None:
        img = Image.open(path).convert("RGBA")
        return img.width, img.height, list(img.getdata())

    data = path.read_bytes()
    if not data.startswith(PNG_SIG):
        raise ValueError(f"Invalid PNG signature: {path}")

    pos = 8
    width = height = bit_depth = color_type = interlace = 0
    plte = b""
    trns = b""
    idat = bytearray()

    while pos < len(data):
        length = struct.unpack(">I", data[pos : pos + 4])[0]
        ctype = data[pos + 4 : pos + 8]
        chunk = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, comp, flt, interlace = struct.unpack(">IIBBBBB", chunk)
            if comp != 0 or flt != 0 or interlace != 0:
                raise ValueError(f"Unsupported PNG compression/interlace in {path} (install Pillow).")
        elif ctype == b"PLTE":
            plte = chunk
        elif ctype == b"tRNS":
            trns = chunk
        elif ctype == b"IDAT":
            idat.extend(chunk)
        elif ctype == b"IEND":
            break

    raw = zlib.decompress(bytes(idat))
    if color_type == 6 and bit_depth == 8:
        stride = width * 4
        buf = _unfilter_scanlines(raw, height, stride, 4)
        pixels = [
            (buf[i], buf[i + 1], buf[i + 2], buf[i + 3])
            for i in range(0, len(buf), 4)
        ]
    elif color_type == 2 and bit_depth == 8:
        stride = width * 3
        buf = _unfilter_scanlines(raw, height, stride, 3)
        pixels = [
            (buf[i], buf[i + 1], buf[i + 2], 255)
            for i in range(0, len(buf), 3)
        ]
    elif color_type == 3 and bit_depth in (4, 8):
        palette = [
            (plte[i], plte[i + 1], plte[i + 2], trns[i // 3] if (i // 3) < len(trns) else 255)
            for i in range(0, len(plte), 3)
        ]
        if bit_depth == 8:
            stride = width
            buf = _unfilter_scanlines(raw, height, stride, 1)
            pixels = [palette[idx] for idx in buf]
        else:
            stride = (width + 1) // 2
            buf = _unfilter_scanlines(raw, height, stride, 1)
            pixels = []
            for y in range(height):
                row = buf[y * stride : (y + 1) * stride]
                for x in range(width):
                    byte = row[x // 2]
                    idx = (byte >> 4) if (x % 2 == 0) else (byte & 0x0F)
                    pixels.append(palette[idx])
    else:
        raise ValueError(
            f"Unsupported PNG format (color_type={color_type}, bit_depth={bit_depth}) in {path}. "
            "Install Pillow for full format support."
        )

    return width, height, pixels


def _png_chunk(ctype: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def write_png_indexed4(
    path: pathlib.Path,
    width: int,
    height: int,
    palette_rgb: list[tuple[int, int, int]],
    indices: list[int],
) -> None:
    """Write a 4-bit indexed PNG with palette index 0 reserved for transparency."""
    if len(palette_rgb) > 16:
        raise ValueError("Indexed 4-bit PNG supports at most 16 palette entries.")

    padded_pal = list(palette_rgb) + [(0, 0, 0)] * (16 - len(palette_rgb))
    plte = b"".join(struct.pack("BBB", r, g, b) for r, g, b in padded_pal)
    trns = b"\x00" + b"\xff" * 15

    raw_rows = bytearray()
    for y in range(height):
        raw_rows.append(0)  # Filter type 0 (None)
        row_start = y * width
        for x in range(0, width, 2):
            hi = indices[row_start + x] & 0x0F
            lo = indices[row_start + x + 1] & 0x0F if (x + 1) < width else 0
            raw_rows.append((hi << 4) | lo)

    ihdr = struct.pack(">IIBBBBB", width, height, 4, 3, 0, 0, 0)
    idat = zlib.compress(bytes(raw_rows), level=9)
    png_bytes = (
        PNG_SIG
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"PLTE", plte)
        + _png_chunk(b"tRNS", trns)
        + _png_chunk(b"IDAT", idat)
        + _png_chunk(b"IEND", b"")
    )
    path.write_bytes(png_bytes)


def write_png_rgba8(
    path: pathlib.Path,
    width: int,
    height: int,
    pixels: list[tuple[int, int, int, int]],
) -> None:
    raw_rows = bytearray()
    for y in range(height):
        raw_rows.append(0)
        row_start = y * width
        for x in range(width):
            r, g, b, a = pixels[row_start + x]
            raw_rows.extend((r, g, b, a))
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw_rows), level=9)
    png_bytes = (
        PNG_SIG
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", idat)
        + _png_chunk(b"IEND", b"")
    )
    path.write_bytes(png_bytes)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Quantize PNG sprites to Mega Drive 9-bit RGB (16-color indexed) for SGDK rescomp."
    )
    parser.add_argument("--input", default="assets_raw/sprites")
    parser.add_argument("--output", default="assets_raw/sprites_md")
    parser.add_argument("--report", default="reports/palette_audit.json")
    parser.add_argument("--res", default="res/sprites.res")
    args = parser.parse_args()

    in_dir = pathlib.Path(args.input)
    out_dir = pathlib.Path(args.output)
    report_path = pathlib.Path(args.report)
    res_path = pathlib.Path(args.res)

    out_dir.mkdir(parents=True, exist_ok=True)
    report_path.parent.mkdir(parents=True, exist_ok=True)
    res_path.parent.mkdir(parents=True, exist_ok=True)

    sprites_report = []
    res_lines = [
        "// Generado automaticamente por quantize_9bit.py (no editar manualmente).",
        "// Paleta: indice 0 reservado para transparencia, maximo 15 colores opacos RGB 9-bit.",
        "",
    ]

    if in_dir.exists():
        for png in sorted(in_dir.glob("*.png")):
            width, height, src_pixels = read_png_rgba(png)

            quant_pixels: list[tuple[int, int, int, int]] = []
            unique_colors: list[tuple[int, int, int]] = []
            color_to_index: dict[tuple[int, int, int], int] = {}
            indices: list[int] = []

            for r, g, b, a in src_pixels:
                if a < 128:
                    quant_pixels.append((0, 0, 0, 0))
                    indices.append(0)
                else:
                    qrgb = (nearest_level(r), nearest_level(g), nearest_level(b))
                    quant_pixels.append((qrgb[0], qrgb[1], qrgb[2], 255))
                    if qrgb not in color_to_index:
                        unique_colors.append(qrgb)
                        color_to_index[qrgb] = len(unique_colors)  # 1..N (0 = transparent)
                    indices.append(color_to_index[qrgb])

            exceeds_15 = len(unique_colors) > 15
            multiple_of_8 = (width % 8 == 0) and (height % 8 == 0)
            warnings: list[str] = []

            if exceeds_15:
                warnings.append(
                    f"Tiene {len(unique_colors)} colores opacos 9-bit (maximo 15 + transparencia)."
                )
            if not multiple_of_8:
                warnings.append(
                    f"Dimensiones {width}x{height} no son multiplo de 8 px para tiles SGDK."
                )

            out_file = out_dir / png.name
            if not exceeds_15:
                # Indice 0 = magenta de referencia visual marcado transparente via tRNS=0
                palette = [(0, 0, 0)] + unique_colors
                write_png_indexed4(out_file, width, height, palette, indices)
                indexed_4bit = True
            else:
                write_png_rgba8(out_file, width, height, quant_pixels)
                indexed_4bit = False

            res_name = sanitize_res_name(png.stem)
            rel_img = f"../{out_dir.as_posix()}/{png.name}"
            if multiple_of_8 and not exceeds_15:
                w_tiles = width // 8
                h_tiles = height // 8
                res_lines.append(f'SPRITE {res_name} "{rel_img}" {w_tiles} {h_tiles} FAST 0')
            else:
                res_lines.append(f'// [OMITIDO] {png.name}: revisar advertencias en {args.report}')

            sprites_report.append(
                {
                    "file": png.name,
                    "res_name": res_name,
                    "width": width,
                    "height": height,
                    "unique_9bit_colors": len(unique_colors),
                    "exceeds_15_opaque_colors": exceeds_15,
                    "multiple_of_8": multiple_of_8,
                    "indexed_4bit": indexed_4bit,
                    "palette_hex": [
                        f"#{r:02X}{g:02X}{b:02X}" for r, g, b in unique_colors[:15]
                    ],
                    "warnings": warnings,
                }
            )

    if len(sprites_report) == 0:
        res_lines.append("// Sin sprites PNG en assets_raw/sprites/.")

    res_path.write_text("\n".join(res_lines) + "\n", encoding="utf-8")

    audit = {
        "backend": "pillow" if Image is not None else "stdlib",
        "levels_9bit": LEVELS,
        "total_sprites": len(sprites_report),
        "warnings_count": sum(len(s["warnings"]) for s in sprites_report),
        "sprites": sprites_report,
    }
    report_path.write_text(json.dumps(audit, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
