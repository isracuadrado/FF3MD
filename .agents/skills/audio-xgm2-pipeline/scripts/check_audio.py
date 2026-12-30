import pathlib
import wave

def main():
    wav_dir = pathlib.Path("assets_raw/sfx")
    issues = []
    if wav_dir.exists():
        for wav in sorted(wav_dir.glob("*.wav")):
            with wave.open(str(wav), "rb") as w:
                if w.getnchannels() != 1:
                    issues.append(f"{wav.name}: debe ser mono")
                if w.getsampwidth() != 1:
                    issues.append(f"{wav.name}: recomendado 8-bit PCM para XGM2")
    print("OK" if not issues else "\n".join(issues))

if __name__ == "__main__":
    main()
