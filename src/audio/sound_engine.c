#include "sound_engine.h"
#include "audio.h"

/**
 * Configuracion estatica de cada SFX (sin heap).
 * Los simbolos sfx_* provienen de res/audio.res compilado por rescomp.
 */
typedef struct
{
    const u8 *data;
    u32 length;
    SoundPCMChannel channel;
    u8 cooldownFrames;
} SoundSfxEntry;

#define SND_NUM_PCM_CHANNELS 3U

/* Cooldowns por canal en frames (60 FPS NTSC) para evitar saturacion PCM. */
static u8 s_channelCooldown[SND_NUM_PCM_CHANNELS];
static bool s_inTransition = FALSE;
static const u8 *s_currentTrack = NULL;

static u8 channelToIndex(SoundPCMChannel ch)
{
    switch (ch)
    {
        case SOUND_PCM_CH1: return 0U;
        case SOUND_PCM_CH2: return 1U;
        case SOUND_PCM_CH3: return 2U;
        default:            return 0U;
    }
}

void soundEngine_init(void)
{
    u8 i;
    for (i = 0U; i < SND_NUM_PCM_CHANNELS; i++)
    {
        s_channelCooldown[i] = 0U;
    }
    s_inTransition = FALSE;
    s_currentTrack = NULL;

    soundEngine_stopAllSfx();
    XGM2_stop();
}

void soundEngine_update(void)
{
    u8 i;
    for (i = 0U; i < SND_NUM_PCM_CHANNELS; i++)
    {
        if (s_channelCooldown[i] > 0U)
        {
            s_channelCooldown[i]--;
        }
    }
}

void soundEngine_beginTransition(void)
{
    s_inTransition = TRUE;
    soundEngine_stopAllSfx();
}

void soundEngine_endTransition(void)
{
    u8 i;
    for (i = 0U; i < SND_NUM_PCM_CHANNELS; i++)
    {
        s_channelCooldown[i] = 0U;
    }
    s_inTransition = FALSE;
}

bool soundEngine_playSfx(SoundSfxId sfxId)
{
    static const SoundSfxEntry s_sfxTable[SND_SFX_COUNT] =
    {
        [SND_SFX_UI_CURSOR] = { sfx_ui_cursor, sizeof(sfx_ui_cursor), SND_CH_UI,     3U },
        [SND_SFX_STEP]      = { sfx_step,      sizeof(sfx_step),      SND_CH_STEP,   8U },
        [SND_SFX_HIT]       = { sfx_hit,       sizeof(sfx_hit),       SND_CH_BATTLE, 4U },
    };

    const SoundSfxEntry *entry;
    u8 chIdx;

    if (s_inTransition)
    {
        return FALSE;
    }

    if ((u16)sfxId >= (u16)SND_SFX_COUNT)
    {
        return FALSE;
    }

    entry = &s_sfxTable[sfxId];
    if ((entry->data == NULL) || (entry->length == 0U))
    {
        return FALSE;
    }

    chIdx = channelToIndex(entry->channel);
    if (s_channelCooldown[chIdx] > 0U)
    {
        return FALSE;
    }

    /* La longitud PCM para XGM2 debe ser multiplo de 256 bytes (validado por check_audio.py). */
    XGM2_playPCM(entry->data, entry->length & ~255U, entry->channel);
    s_channelCooldown[chIdx] = entry->cooldownFrames;
    return TRUE;
}

void soundEngine_stopAllSfx(void)
{
    XGM2_stopPCM(SOUND_PCM_CH1);
    XGM2_stopPCM(SOUND_PCM_CH2);
    XGM2_stopPCM(SOUND_PCM_CH3);
}

void soundEngine_playMusic(const u8 *xgm2Track)
{
    if ((xgm2Track == NULL) || (xgm2Track == s_currentTrack))
    {
        return;
    }
    s_currentTrack = xgm2Track;
    XGM2_play(xgm2Track);
}

void soundEngine_stopMusic(void)
{
    s_currentTrack = NULL;
    XGM2_stop();
}

void soundEngine_pauseMusic(void)
{
    XGM2_pause();
}

void soundEngine_resumeMusic(void)
{
    XGM2_resume();
}
