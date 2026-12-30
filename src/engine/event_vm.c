#include "event_vm.h"
#include "scene_manager.h"
#include "ui_text.h"
#include "../audio/sound_engine.h"

#define EVENT_MAX_GIL 999999U

static SaveState *s_save = NULL;
static const EventDialogEntry *s_dialogs = NULL;
static u16 s_dialogCount = 0U;

static const u8 *s_code = NULL;
static u16 s_codeLen = 0U;
static u16 s_pc = 0U;
static bool s_running = FALSE;
static bool s_waitDialog = FALSE;
static u8 s_waitFrames = 0U;

/* Script de demostracion original:
 * - Si el flag 1 ya esta activo, salta a EV_OP_DIALOG 1.
 * - Si no, muestra dialogo 0, suena cursor, suma 50 gil y activa flag 1. */
const u8 g_eventDemoSign[] =
{
    EV_OP_JUMP_IF_FLAG, 1U, 13U,
    EV_OP_DIALOG,       0U,
    EV_OP_PLAY_SFX,     (u8)SND_SFX_UI_CURSOR,
    EV_OP_ADD_GIL,      50U, 0U,
    EV_OP_SET_FLAG,     1U,
    EV_OP_END,
    EV_OP_DIALOG,       1U,
    EV_OP_END
};

const u16 g_eventDemoSignLen = (u16)sizeof(g_eventDemoSign);

void eventVm_init(SaveState *saveState, const EventDialogEntry *dialogs, u16 dialogCount)
{
    s_save = saveState;
    s_dialogs = dialogs;
    s_dialogCount = dialogCount;
    s_code = NULL;
    s_codeLen = 0U;
    s_pc = 0U;
    s_running = FALSE;
    s_waitDialog = FALSE;
    s_waitFrames = 0U;
}

bool eventVm_start(const u8 *bytecode, u16 length)
{
    if ((bytecode == NULL) || (length == 0U))
    {
        return FALSE;
    }
    s_code = bytecode;
    s_codeLen = length;
    s_pc = 0U;
    s_running = TRUE;
    s_waitDialog = FALSE;
    s_waitFrames = 0U;
    return TRUE;
}

void eventVm_stop(void)
{
    s_running = FALSE;
    s_waitDialog = FALSE;
    s_waitFrames = 0U;
}

bool eventVm_isRunning(void)
{
    return s_running;
}

static bool readByte(u8 *out)
{
    if (s_pc >= s_codeLen)
    {
        return FALSE;
    }
    *out = s_code[s_pc++];
    return TRUE;
}

void eventVm_update(void)
{
    u8 steps = 0U;

    if (!s_running || (s_code == NULL))
    {
        return;
    }

    if (s_waitDialog)
    {
        if (uiText_isActive())
        {
            return;
        }
        s_waitDialog = FALSE;
    }

    if (s_waitFrames > 0U)
    {
        s_waitFrames--;
        return;
    }

    while (s_running && (steps < EVENT_MAX_STEPS_PER_FRAME))
    {
        u8 op = EV_OP_END;
        u8 a = 0U;
        u8 b = 0U;

        if (!readByte(&op))
        {
            eventVm_stop();
            break;
        }

        steps++;

        switch ((EventOpcode)op)
        {
            case EV_OP_END:
                eventVm_stop();
                break;

            case EV_OP_DIALOG:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                if ((s_dialogs != NULL) && (a < s_dialogCount))
                {
                    uiText_open(s_dialogs[a].speaker, s_dialogs[a].message);
                    s_waitDialog = TRUE;
                    return;
                }
                break;

            case EV_OP_SET_FLAG:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                saveSram_setFlag(s_save, a, TRUE);
                break;

            case EV_OP_CLR_FLAG:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                saveSram_setFlag(s_save, a, FALSE);
                break;

            case EV_OP_JUMP_IF_FLAG:
                if (!readByte(&a) || !readByte(&b))
                {
                    eventVm_stop();
                    break;
                }
                if (saveSram_getFlag(s_save, a) && (b < s_codeLen))
                {
                    s_pc = b;
                }
                break;

            case EV_OP_JUMP:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                if (a < s_codeLen)
                {
                    s_pc = a;
                }
                else
                {
                    eventVm_stop();
                }
                break;

            case EV_OP_WAIT_FRAMES:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                s_waitFrames = a;
                return;

            case EV_OP_PLAY_SFX:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                soundEngine_playSfx((SoundSfxId)a);
                break;

            case EV_OP_START_BATTLE:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                (void)a; /* Reservado para tabla de encuentros */
                sceneManager_request(SCENE_BATTLE);
                eventVm_stop();
                return;

            case EV_OP_CHANGE_SCENE:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                sceneManager_request((SceneId)a);
                eventVm_stop();
                return;

            case EV_OP_ADD_GIL:
                if (!readByte(&a) || !readByte(&b))
                {
                    eventVm_stop();
                    break;
                }
                if (s_save != NULL)
                {
                    u32 delta = (u32)a | ((u32)b << 8);
                    u32 total = s_save->gil + delta;
                    s_save->gil = (total > EVENT_MAX_GIL) ? EVENT_MAX_GIL : total;
                }
                break;

            case EV_OP_SAVE_SLOT:
                if (!readByte(&a))
                {
                    eventVm_stop();
                    break;
                }
                if (s_save != NULL)
                {
                    saveSram_save(a, s_save);
                }
                break;

            default:
                /* Opcode desconocido: detiene el script con seguridad. */
                eventVm_stop();
                break;
        }
    }
}
