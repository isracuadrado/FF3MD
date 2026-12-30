#ifndef FF6MD_ATB_ENGINE_H
#define FF6MD_ATB_ENGINE_H

#include <genesis.h>

#define ATB_MAX_HEROES        4U
#define ATB_MAX_ENEMIES       4U
#define ATB_MAX_ACTORS        (ATB_MAX_HEROES + ATB_MAX_ENEMIES)
#define ATB_GAUGE_MAX         65535U
#define ATB_QUEUE_CAPACITY    16U

#define ATB_STATUS_KO         0x01U
#define ATB_STATUS_HASTE      0x02U
#define ATB_STATUS_SLOW       0x04U
#define ATB_STATUS_STOP       0x08U
#define ATB_STATUS_DEFEND     0x10U

typedef enum
{
    ATB_MODE_ACTIVE = 0,
    ATB_MODE_WAIT
} AtbMode;

typedef enum
{
    ATB_STATE_CHARGING = 0,
    ATB_STATE_READY,
    ATB_STATE_QUEUED,
    ATB_STATE_ACTING,
    ATB_STATE_KO
} AtbActorState;

typedef enum
{
    ACT_ATTACK = 0,
    ACT_MAGIC,
    ACT_DEFEND,
    ACT_ITEM,
    ACT_FLEE
} BattleActionKind;

typedef enum
{
    ATB_OUTCOME_NONE = 0,
    ATB_OUTCOME_ONGOING,
    ATB_OUTCOME_VICTORY,
    ATB_OUTCOME_DEFEAT,
    ATB_OUTCOME_FLED
} BattleOutcome;

typedef struct
{
    u8            id;
    bool          isHero;
    u8            level;
    u8            speed;
    u8            atk;
    u8            def;
    u8            mag;
    u8            mdef;
    u16           hp;
    u16           maxHp;
    u16           mp;
    u16           maxMp;
    u16           atbGauge;
    u8            status;
    AtbActorState state;
} BattleActor;

typedef struct
{
    u8               actorId;
    u8               targetId;
    BattleActionKind kind;
    u16              power;      /* Potencia magica o curacion de item */
    u16              mpCost;
} BattleAction;

typedef struct
{
    BattleAction items[ATB_QUEUE_CAPACITY];
    u8           head;
    u8           tail;
    u8           count;
} ActionQueue;

typedef struct
{
    BattleAction action;
    u16          amount;
    bool         isHeal;
    bool         isCrit;
    bool         targetKo;
} BattleResolution;

typedef void (*AtbEventCallback)(const BattleResolution *result);

/** Inicializa combate, cola FIFO, RNG determinista y modo Active/Wait. */
void atbEngine_init(AtbMode mode, u8 battleSpeed, u32 rngSeed, AtbEventCallback onResolve);

/** Registra un combatiente en el slot [0..ATB_MAX_ACTORS-1]. */
void atbEngine_setActor(u8 slot, const BattleActor *actor);

/** Indica si el menu de seleccion de comando/objetivo esta abierto (pausa ATB en modo WAIT). */
void atbEngine_setMenuOpen(bool isOpen);

/** Encola una accion en la cola FIFO (devuelve FALSE si esta llena o el actor no esta listo). */
bool atbEngine_enqueueAction(const BattleAction *action);

/** Actualiza acumulacion ATB y resolucion secuencial de la cola FIFO (1 vez por frame). */
BattleOutcome atbEngine_update(void);

/** Calcula dano fisico/magico determinista de 16 bits con varianza 224..255/256. */
u16 atbEngine_computeDamage(const BattleActor *attacker,
                            const BattleActor *defender,
                            BattleActionKind kind,
                            u16 power,
                            bool *outIsCrit);

/** Consulta de estado y cola para HUD / escena de batalla. */
const BattleActor *atbEngine_getActor(u8 slot);
u8 atbEngine_getQueueCount(void);
BattleOutcome atbEngine_getOutcome(void);
AtbMode atbEngine_getMode(void);

#endif /* FF6MD_ATB_ENGINE_H */
