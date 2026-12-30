# AGENTS.md — FF6-MD Homebrew (SGDK)

## Regla fundamental
Este proyecto es una reimplementación original inspirada en *Final Fantasy VI* para SEGA Mega Drive / Genesis usando **SGDK**.
No intentes equivalencias byte-a-byte con ROMs de SNES ni incluyas binarios protegidos en el repositorio.

## Roles y asignación de skills
- **ArchitectAgent**: `src/engine/`, mapas de VRAM/CRAM, `SaveState`, SRAM. Skills: `sgdk-architecture`.
- **VisualAgent**: conversión 15-bit -> 9-bit, subpaletas de 16 colores, `res/*.res`. Skills: `sprite-palette-9bit`.
- **AudioAgent**: validación VGM/WAV, `res/audio.res`, wrapper `XGM2`. Skills: `audio-xgm2-pipeline`.
- **GameplayAgent**: mapas, diálogos, ATB, cola de acciones, bytecode de eventos. Skills: `combat-atb-engine`, `sgdk-architecture`.
- **QAAgent**: compilación SGDK, límites de memoria, emulador, diffs. Skills: `qa-parity-emulator`.

## Guardrails
- Prohibido `malloc`/`free` dentro de `update()` o interrupciones.
- Todo cambio en `res/` debe incluir validación o informe de salida.
