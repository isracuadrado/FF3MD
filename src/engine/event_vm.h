#ifndef FF6MD_EVENT_VM_H
#define FF6MD_EVENT_VM_H

#include <genesis.h>
#include "save_sram.h"

#define EVENT_MAX_STEPS_PER_FRAME 16U

typedef enum
{
    EV_OP_END = 0x00,
    EV_OP_DIALOG = 0x01,       /* [op, dialogId] */
    EV_OP_SET_FLAG = 0x02,     /* [op, flagId] */
    EV_OP_CLR_FLAG = 0x03,     /* [op, flagId] */
    EV_OP_JUMP_IF_FLAG = 0x04, /* [op, flagId, targetPc] */
    EV_OP_JUMP = 0x05,         /* [op, targetPc] */
    EV_OP_WAIT_FRAMES = 0x06,  /* [op, frames] */
    EV_OP_PLAY_SFX = 0x07,     /* [op, sfxId] */
    EV_OP_START_BATTLE = 0x08, /* [op, encounterId] */
    EV_OP_CHANGE_SCENE = 0x09, /* [op, sceneId] */
    EV_OP_ADD_GIL = 0x0A,      /* [op, lo, hi] */
    EV_OP_SAVE_SLOT = 0x0B     /* [op, slot] */
} EventOpcode;

typedef struct
{
    const char *speaker;
    const char *message;
} EventDialogEntry;

/** Inicializa la VM de eventos vinculandola a un SaveState y tabla de dialogos. */
void eventVm_init(SaveState *saveState, const EventDialogEntry *dialogs, u16 dialogCount);

/** Arranca la ejecucion de un script bytecode estatico. */
bool eventVm_start(const u8 *bytecode, u16 length);

/** Ejecuta hasta EVENT_MAX_STEPS_PER_FRAME opcodes (sin bloqueos ni heap). */
void eventVm_update(void);

/** Detiene inmediatamente el script actual. */
void eventVm_stop(void);

/** Indica si hay un script en ejecucion. */
bool eventVm_isRunning(void);

/** Script de ejemplo original para validacion de triggers. */
extern const u8 g_eventDemoSign[];
extern const u16 g_eventDemoSignLen;

#endif /* FF6MD_EVENT_VM_H */
