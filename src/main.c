/**
 * FF6-MD Homebrew (SGDK)
 * Fase 1: Arranque determinista a 60 FPS, mandos, Sprite Engine y texto VDP.
 *
 * Restricciones respetadas:
 * - Cero asignaciones dinamicas (malloc/free) en el bucle principal.
 * - Exactamente una llamada a SPR_update() por frame.
 * - Estructuras estaticas acordes a los 64 KB de RAM de Mega Drive.
 */

#include <genesis.h>

/* Buffers estaticos para el marcador de debug (sin heap). */
static char s_frameBuf[12];
static u32 s_frameCount = 0;
static u16 s_lastPadLabel = 0xFFFFU;

static void drawBootOverlay(void)
{
    /* PAL0 reservada para UI y texto (ver vdp-memory-map.md). */
    PAL_setColor(0, RGB24_TO_VDPCOLOR(0x001028));
    PAL_setColor(15, RGB24_TO_VDPCOLOR(0xFFFFFF));

    VDP_setScreenWidth320();
    VDP_setTextPlane(BG_A);
    VDP_setTextPalette(PAL0);

    VDP_drawText("FF6-MD HOMEBREW",       12,  8);
    VDP_drawText("PHASE 1 - BOOT OK",     11, 10);
    VDP_drawText("SGDK: VDP + JOY + SPR",  9, 13);
    VDP_drawText("TARGET: 60 FPS (VINT)",  9, 14);
    VDP_drawText("FRAME:",                11, 17);
    VDP_drawText("PAD1 :",                11, 19);
    VDP_drawText("IDLE ",                 18, 19);
}

static void updateDebugHud(void)
{
    const u16 pad = JOY_readJoypad(JOY_1);
    u16 padLabel;

    /* Actualiza el contador cada 6 frames (~10 Hz) para minimizar transferencias VDP. */
    if ((s_frameCount % 6U) == 0U)
    {
        uintToStr(s_frameCount, s_frameBuf, 8);
        VDP_drawText(s_frameBuf, 18, 17);
    }

    if (pad & BUTTON_START)
    {
        padLabel = 2U;
    }
    else if (pad != 0U)
    {
        padLabel = 1U;
    }
    else
    {
        padLabel = 0U;
    }

    if (padLabel != s_lastPadLabel)
    {
        s_lastPadLabel = padLabel;
        if (padLabel == 2U)
        {
            VDP_drawText("START", 18, 19);
        }
        else if (padLabel == 1U)
        {
            VDP_drawText("INPUT", 18, 19);
        }
        else
        {
            VDP_drawText("IDLE ", 18, 19);
        }
    }
}

int main(bool hardReset)
{
    (void)hardReset;

    /* Inicializacion base de hardware y subsistemas SGDK. */
    JOY_init();
    SPR_init();

    drawBootOverlay();

    /* Bucle principal determinista sincronizado con VBlank (60 FPS NTSC). */
    while (TRUE)
    {
        s_frameCount++;

        updateDebugHud();

        /* Unica llamada a SPR_update() por frame. */
        SPR_update();

        /* Espera al VBlank y procesa DMA, lectura de mandos y tareas del sistema. */
        SYS_doVBlankProcess();
    }

    return 0;
}
