---
name: sgdk-architecture
description: Diseña escenas, mapas de VRAM/CRAM, SaveState y contratos de datos en SGDK.
---

# Arquitectura SGDK
- Separa `SCENE_TITLE`, `SCENE_MAP`, `SCENE_BATTLE` y `SCENE_MENU` con `SceneVTable`.
- Limpia `SPR_reset()` y planos VDP en transiciones tras `PAL_fadeOutAll()`.
