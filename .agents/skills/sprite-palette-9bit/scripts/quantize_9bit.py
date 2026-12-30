import argparse
import json
import pathlib
from PIL import Image

LEVELS = [0, 36, 73, 109, 146, 182, 219, 255]

def nearest_level(v: int) -> int:
    return min(LEVELS, key=lambda x: abs(x - v))

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", default="assets_raw/sprites")
    parser.add_argument("--output", default="assets_raw/sprites_md")
    parser.add_argument("--report", default="reports/palette_audit.json")
    args = parser.parse_args()

    in_dir = pathlib.Path(args.input)
    out_dir = pathlib.Path(args.output)
    out_dir.mkdir(parents=True, exist_ok=True)
    pathlib.Path(args.report).parent.mkdir(parents=True, exist_ok=True)

    report = []
    if in_dir.exists():
        for png in sorted(in_dir.glob("*.png")):
            img = Image.open(png).convert("RGBA")
            px = img.load()
            colors = set()
            for y in range(img.height):
                for x in range(img.width):
                    r, g, b, a = px[x, y]
                    if a < 128:
                        px[x, y] = (0, 0, 0, 0)
                    else:
                        qr, qg, qb = nearest_level(r), nearest_level(g), nearest_level(b)
                        px[x, y] = (qr, qg, qb, 255)
                        colors.add((qr, qg, qb))
            img.save(out_dir / png.name)
            report.append({
                "file": png.name,
                "unique_9bit_colors": len(colors),
                "exceeds_15_opaque_colors": len(colors) > 15,
            })

    pathlib.write_text(json.dumps(report, indent=2), encoding="utf-8")

if __name__ == "__main__":
    main()
