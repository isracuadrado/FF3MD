import argparse
import json
import pathlib
import re
import wave

VALID_XGM2_RATES = {6650, 13300}
VGM_MAGIC = b"Vgm "


def sanitize_res_name(stem: str, prefix: str) -> str:
    clean = re.sub(r"[^a-zA-Z0-9_]", "_", stem).lower()
    if not clean:
        clean = prefix
    elif not clean.startswith(prefix):
        clean = f"{prefix}{clean}"
    return clean


def pick_xgm2_rate(sample_rate: int) -> int:
    return 6650 if sample_rate <= 9975 else 13300


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Valida WAV/VGM para XGM2, genera res/audio.res y reports/audio_audit.json."
    )
    parser.add_argument("--sfx-dir", default="assets_raw/sfx")
    parser.add_argument("--music-dir", default="assets_raw/music")
    parser.add_argument("--res", default="res/audio.res")
    parser.add_argument("--report", default="reports/audio_audit.json")
    args = parser.parse_args()

    wav_dir = pathlib.Path(args.sfx_dir)
    music_dir = pathlib.Path(args.music_dir)
    res_path = pathlib.Path(args.res)
    report_path = pathlib.Path(args.report)

    res_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.parent.mkdir(parents=True, exist_ok=True)

    issues: list[str] = []
    sfx_report: list[dict] = []
    music_report: list[dict] = []
    res_lines = [
        "// Generado automaticamente por check_audio.py (no editar manualmente).",
        "// Driver: XGM2 (WAV mono 8-bit PCM a 13300 Hz o 6650 Hz; musica en VGM).",
        "",
    ]

    if wav_dir.exists():
        for wav in sorted(wav_dir.glob("*.wav")):
            entry_issues: list[str] = []
            with wave.open(str(wav), "rb") as w:
                channels = w.getnchannels()
                sampwidth = w.getsampwidth()
                framerate = w.getframerate()
                nframes = w.getnframes()

            raw_bytes = nframes * channels * sampwidth
            aligned_256 = (raw_bytes % 256) == 0
            target_rate = pick_xgm2_rate(framerate)

            if channels != 1:
                entry_issues.append(f"{wav.name}: debe ser mono (actual: {channels} canales)")
            if sampwidth != 1:
                entry_issues.append(f"{wav.name}: recomendado 8-bit PCM para XGM2 (actual: {sampwidth * 8}-bit)")
            if framerate not in VALID_XGM2_RATES:
                entry_issues.append(
                    f"{wav.name}: frecuencia {framerate} Hz sera remuestreada a {target_rate} Hz por rescomp"
                )
            if not aligned_256:
                entry_issues.append(
                    f"{wav.name}: {raw_bytes} bytes PCM no es multiplo de 256 (rescomp aplicara padding)"
                )

            res_name = sanitize_res_name(wav.stem, "sfx_")
            rel_path = f"../{wav.as_posix()}"
            if channels == 1:
                res_lines.append(f'WAV {res_name} "{rel_path}" XGM2 {target_rate}')
            else:
                res_lines.append(f'// [OMITIDO] {wav.name}: debe ser mono para XGM2')

            issues.extend(entry_issues)
            sfx_report.append(
                {
                    "file": wav.name,
                    "res_name": res_name,
                    "channels": channels,
                    "sample_width_bits": sampwidth * 8,
                    "sample_rate_hz": framerate,
                    "xgm2_target_rate_hz": target_rate,
                    "pcm_bytes": raw_bytes,
                    "aligned_256": aligned_256,
                    "issues": entry_issues,
                }
            )

    if music_dir.exists():
        for vgm in sorted(music_dir.glob("*.vgm")):
            data = vgm.read_bytes()
            entry_issues = []
            valid_header = data.startswith(VGM_MAGIC)
            if not valid_header:
                entry_issues.append(f"{vgm.name}: cabecera VGM invalida (se esperaba 'Vgm ')")

            res_name = sanitize_res_name(vgm.stem, "bgm_")
            rel_path = f"../{vgm.as_posix()}"
            if valid_header:
                res_lines.append(f'XGM2 {res_name} "{rel_path}"')
            else:
                res_lines.append(f'// [OMITIDO] {vgm.name}: cabecera VGM invalida')

            issues.extend(entry_issues)
            music_report.append(
                {
                    "file": vgm.name,
                    "res_name": res_name,
                    "size_bytes": len(data),
                    "valid_vgm_header": valid_header,
                    "issues": entry_issues,
                }
            )

    if not sfx_report and not music_report:
        res_lines.append("// Sin archivos WAV/VGM en assets_raw/sfx/ o assets_raw/music/.")

    res_path.write_text("\n".join(res_lines) + "\n", encoding="utf-8")

    audit = {
        "driver": "XGM2",
        "valid_rates_hz": sorted(VALID_XGM2_RATES),
        "total_sfx": len(sfx_report),
        "total_music": len(music_report),
        "issues_count": len(issues),
        "sfx": sfx_report,
        "music": music_report,
    }
    report_path.write_text(json.dumps(audit, indent=2) + "\n", encoding="utf-8")

    print("OK" if not issues else "\n".join(issues))


if __name__ == "__main__":
    main()
