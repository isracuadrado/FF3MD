/**
 * FF6-MD Homebrew (SGDK)
 * Fase 4: Bucle determinista a 60 FPS integrado con SceneManager y SoundEngine (XGM2).
 *
 * Restricciones respetadas:
 * - Cero asignaciones dinamicas (malloc/free) en el bucle principal.
 * - Exactamente una llamada a SPR_update() por frame.
 * - Transiciones de escena con PAL_fadeOutAll(), SPR_reset() y limpieza de planos VDP.
 */

#include <genesis.h>
#include "audio/sound_engine.h"
#include "engine/scene_manager.h"

int main(bool hardReset)
{
    u16 prevPad = 0U;

    (void)hardReset;

    /* Inicializacion base de hardware y subsistemas SGDK. */
    JOY_init();
    SPR_init();
    soundEngine_init();
    sceneManager_init(SCENE_TITLE);

    /* Bucle principal determinista sincronizado con VBlank (60 FPS NTSC). */
    while (TRUE)
    {
        const u16 pad = JOY_readJoypad(JOY_1);
        const u16 padPressed = pad & (u16)(~prevPad);
        prevPad = pad;

        soundEngine_update();
        sceneManager_update(pad, padPressed);

        /* Unica llamada a SPR_update() por frame. */
        SPR_update();

        /* Espera al VBlank y procesa DMA, lectura de mandos y tareas del sistema. */
        SYS_doVBlankProcess();
    }

    return 0;
}
