#ifndef FF6MD_SOUND_ENGINE_H
#define FF6MD_SOUND_ENGINE_H

#include <genesis.h>

/**
 * Canales PCM reservados para el driver XGM2 (3 canales mezclados por Z80).
 * - SND_CH_BATTLE: efectos de combate (prioridad alta).
 * - SND_CH_UI:     cursor, confirmacion y cancelar en menus/HUD.
 * - SND_CH_STEP:   pasos y foley ligero (baja prioridad).
 */
#define SND_CH_BATTLE  SOUND_PCM_CH1
#define SND_CH_UI      SOUND_PCM_CH2
#define SND_CH_STEP    SOUND_PCM_CH3

typedef enum
{
    SND_SFX_UI_CURSOR = 0,
    SND_SFX_STEP,
    SND_SFX_HIT,
    SND_SFX_COUNT
} SoundSfxId;

/** Inicializa el estado estatico del wrapper XGM2 y detiene cualquier audio previo. */
void soundEngine_init(void);

/** Debe llamarse exactamente una vez por frame para actualizar los cooldowns anti-saturacion. */
void soundEngine_update(void);

/** Activa bloqueo de disparos PCM y limpia canales antes de una transicion de escena/fade. */
void soundEngine_beginTransition(void);

/** Rehabilita disparos PCM tras finalizar la transicion de escena. */
void soundEngine_endTransition(void);

/** Reproduce un efecto de sonido respetando canal reservado y cooldown. */
bool soundEngine_playSfx(SoundSfxId sfxId);

/** Detiene los 3 canales PCM activos. */
void soundEngine_stopAllSfx(void);

/** Wrapper seguro para musica XGM2 (sin asignaciones dinamicas). */
void soundEngine_playMusic(const u8 *xgm2Track);
void soundEngine_stopMusic(void);
void soundEngine_pauseMusic(void);
void soundEngine_resumeMusic(void);

#endif /* FF6MD_SOUND_ENGINE_H */
