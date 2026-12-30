#include "atb_engine.h"
#include "../audio/sound_engine.h"

#define ATB_ACTION_RESOLVE_FRAMES 18U
#define ATB_BASE_SPEED_FACTOR     24U

static BattleActor s_actors[ATB_MAX_ACTORS];
static ActionQueue s_queue;
static AtbMode s_mode = ATB_MODE_WAIT;
static u8 s_battleSpeed = 3U; /* 1 (rapido) .. 6 (lento) */
static bool s_menuOpen = FALSE;
static bool s_actionActive = FALSE;
static u8 s_actionTimer = 0U;
static BattleAction s_activeAction;
static BattleOutcome s_outcome = ATB_OUTCOME_ONGOING;
static u32 s_rngState = 0x12345678U;
static AtbEventCallback s_onResolve = NULL;

/* PRNG LCG determinista de 32 bits (sin estado global oculto ni floats). */
static u16 nextRand16(void)
{
    s_rngState = s_rngState * 1664525U + 1013904223U;
    return (u16)(s_rngState >> 16);
}

static void queueReset(void)
{
    s_queue.head = 0U;
    s_queue.tail = 0U;
    s_queue.count = 0U;
}

static bool queuePush(const BattleAction *action)
{
    if ((action == NULL) || (s_queue.count >= ATB_QUEUE_CAPACITY))
    {
        return FALSE;
    }
    s_queue.items[s_queue.tail] = *action;
    s_queue.tail = (u8)((s_queue.tail + 1U) % ATB_QUEUE_CAPACITY);
    s_queue.count++;
    return TRUE;
}

static bool queuePop(BattleAction *out)
{
    if ((out == NULL) || (s_queue.count == 0U))
    {
        return FALSE;
    }
    *out = s_queue.items[s_queue.head];
    s_queue.head = (u8)((s_queue.head + 1U) % ATB_QUEUE_CAPACITY);
    s_queue.count--;
    return TRUE;
}

static u16 computeAtbIncrement(const BattleActor *actor)
{
    u32 step;
    u32 speedDiv;

    if ((actor->status & (ATB_STATUS_KO | ATB_STATUS_STOP)) != 0U)
    {
        return 0U;
    }

    speedDiv = (u32)(s_battleSpeed + 1U);
    step = ((u32)actor->speed * ATB_BASE_SPEED_FACTOR) / speedDiv;

    if (actor->status & ATB_STATUS_HASTE)
    {
        step = (step * 3U) / 2U;
    }
    else if (actor->status & ATB_STATUS_SLOW)
    {
        step = (step * 2U) / 3U;
    }

    if (step == 0U)
    {
        step = 1U;
    }
    if (step > 4096U)
    {
        step = 4096U;
    }
    return (u16)step;
}

static void evaluateOutcome(void)
{
    bool heroesAlive = FALSE;
    bool enemiesAlive = FALSE;
    u8 i;

    if (s_outcome == ATB_OUTCOME_FLED)
    {
        return;
    }

    for (i = 0U; i < ATB_MAX_ACTORS; i++)
    {
        if ((s_actors[i].maxHp == 0U) || ((s_actors[i].status & ATB_STATUS_KO) != 0U))
        {
            continue;
        }
        if (s_actors[i].isHero)
        {
            heroesAlive = TRUE;
        }
        else
        {
            enemiesAlive = TRUE;
        }
    }

    if (!enemiesAlive)
    {
        s_outcome = ATB_OUTCOME_VICTORY;
    }
    else if (!heroesAlive)
    {
        s_outcome = ATB_OUTCOME_DEFEAT;
    }
    else
    {
        s_outcome = ATB_OUTCOME_ONGOING;
    }
}

u16 atbEngine_computeDamage(const BattleActor *attacker,
                            const BattleActor *defender,
                            BattleActionKind kind,
                            u16 power,
                            bool *outIsCrit)
{
    u32 baseDmg;
    u32 defense;
    u32 mitigated;
    u32 variance;
    u32 total;
    bool isCrit = FALSE;

    if (outIsCrit != NULL)
    {
        *outIsCrit = FALSE;
    }

    if ((attacker == NULL) || (defender == NULL))
    {
        return 0U;
    }

    if (kind == ACT_MAGIC)
    {
        const u32 effPower = (power > 0U) ? (u32)power : 24U;
        baseDmg = effPower + ((u32)attacker->mag * ((u32)attacker->level + 16U)) / 16U;
        defense = (defender->mdef > 240U) ? 240U : (u32)defender->mdef;
    }
    else
    {
        baseDmg = (u32)attacker->atk * 4U
                + (((u32)attacker->level * (u32)attacker->level * (u32)attacker->atk) / 256U);
        defense = (defender->def > 240U) ? 240U : (u32)defender->def;

        /* Critico determinista 1/16 solo en ataque fisico. */
        if ((nextRand16() & 0x000FU) == 0U)
        {
            isCrit = TRUE;
            baseDmg <<= 1;
        }
    }

    mitigated = (baseDmg * (256U - defense)) / 256U;
    if ((defender->status & ATB_STATUS_DEFEND) != 0U)
    {
        mitigated >>= 1;
    }

    /* Varianza determinista 224/256..255/256 (~87.5%..99.6%). */
    variance = 224U + (u32)(nextRand16() & 0x001FU);
    total = (mitigated * variance) / 256U;

    if (total == 0U)
    {
        total = 1U;
    }
    if (total > 9999U)
    {
        total = 9999U;
    }

    if (outIsCrit != NULL)
    {
        *outIsCrit = isCrit;
    }

    return (u16)total;
}

static u8 findFirstAliveTarget(bool preferEnemy)
{
    u8 i;
    for (i = 0U; i < ATB_MAX_ACTORS; i++)
    {
        if ((s_actors[i].maxHp > 0U) &&
            ((s_actors[i].status & ATB_STATUS_KO) == 0U) &&
            (s_actors[i].isHero != preferEnemy))
        {
            return i;
        }
    }
    return ATB_MAX_ACTORS;
}

static void resolveActiveAction(void)
{
    BattleActor *actor;
    BattleActor *target;
    BattleResolution res;
    u8 targetId;

    if (s_activeAction.actorId >= ATB_MAX_ACTORS)
    {
        return;
    }

    actor = &s_actors[s_activeAction.actorId];
    if ((actor->status & ATB_STATUS_KO) != 0U)
    {
        actor->state = ATB_STATE_KO;
        return;
    }

    res.action = s_activeAction;
    res.amount = 0U;
    res.isHeal = FALSE;
    res.isCrit = FALSE;
    res.targetKo = FALSE;

    if (s_activeAction.kind == ACT_DEFEND)
    {
        actor->status |= ATB_STATUS_DEFEND;
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
    }
    else if (s_activeAction.kind == ACT_FLEE)
    {
        soundEngine_playSfx(SND_SFX_STEP);
        if ((nextRand16() & 0x0003U) != 0U)
        {
            s_outcome = ATB_OUTCOME_FLED;
        }
    }
    else if (s_activeAction.kind == ACT_ITEM)
    {
        targetId = s_activeAction.targetId;
        if (targetId < ATB_MAX_ACTORS)
        {
            target = &s_actors[targetId];
            if ((target->maxHp > 0U) && ((target->status & ATB_STATUS_KO) == 0U))
            {
                const u16 heal = (s_activeAction.power > 0U) ? s_activeAction.power : 50U;
                u32 newHp = (u32)target->hp + heal;
                if (newHp > target->maxHp) newHp = target->maxHp;
                target->hp = (u16)newHp;
                res.amount = heal;
                res.isHeal = TRUE;
                soundEngine_playSfx(SND_SFX_UI_CURSOR);
            }
        }
    }
    else
    {
        /* ACT_ATTACK o ACT_MAGIC */
        if ((s_activeAction.kind == ACT_MAGIC) && (actor->mp >= s_activeAction.mpCost))
        {
            actor->mp = (u16)(actor->mp - s_activeAction.mpCost);
        }

        targetId = s_activeAction.targetId;
        if ((targetId >= ATB_MAX_ACTORS) ||
            (s_actors[targetId].maxHp == 0U) ||
            ((s_actors[targetId].status & ATB_STATUS_KO) != 0U))
        {
            targetId = findFirstAliveTarget(actor->isHero);
            res.action.targetId = targetId;
        }

        if (targetId < ATB_MAX_ACTORS)
        {
            target = &s_actors[targetId];
            res.amount = atbEngine_computeDamage(
                actor,
                target,
                s_activeAction.kind,
                s_activeAction.power,
                &res.isCrit
            );

            if (res.amount >= target->hp)
            {
                target->hp = 0U;
                target->status |= ATB_STATUS_KO;
                target->state = ATB_STATE_KO;
                target->atbGauge = 0U;
                res.targetKo = TRUE;
            }
            else
            {
                target->hp = (u16)(target->hp - res.amount);
            }

            soundEngine_playSfx(SND_SFX_HIT);
        }
    }

    actor->atbGauge = 0U;
    if ((actor->status & ATB_STATUS_KO) == 0U)
    {
        actor->state = ATB_STATE_CHARGING;
    }

    if (s_onResolve != NULL)
    {
        s_onResolve(&res);
    }

    evaluateOutcome();
}

void atbEngine_init(AtbMode mode, u8 battleSpeed, u32 rngSeed, AtbEventCallback onResolve)
{
    u8 i;
    for (i = 0U; i < ATB_MAX_ACTORS; i++)
    {
        s_actors[i].id = i;
        s_actors[i].maxHp = 0U;
        s_actors[i].hp = 0U;
        s_actors[i].atbGauge = 0U;
        s_actors[i].status = ATB_STATUS_KO;
        s_actors[i].state = ATB_STATE_KO;
    }

    queueReset();
    s_mode = mode;
    s_battleSpeed = (battleSpeed < 1U) ? 1U : ((battleSpeed > 6U) ? 6U : battleSpeed);
    s_menuOpen = FALSE;
    s_actionActive = FALSE;
    s_actionTimer = 0U;
    s_outcome = ATB_OUTCOME_ONGOING;
    s_rngState = (rngSeed != 0U) ? rngSeed : 0x12345678U;
    s_onResolve = onResolve;
}

void atbEngine_setActor(u8 slot, const BattleActor *actor)
{
    if ((slot >= ATB_MAX_ACTORS) || (actor == NULL))
    {
        return;
    }
    s_actors[slot] = *actor;
    s_actors[slot].id = slot;
    if (s_actors[slot].hp == 0U)
    {
        s_actors[slot].status |= ATB_STATUS_KO;
        s_actors[slot].state = ATB_STATE_KO;
    }
    else
    {
        s_actors[slot].state = (s_actors[slot].atbGauge >= ATB_GAUGE_MAX)
            ? ATB_STATE_READY
            : ATB_STATE_CHARGING;
    }
}

void atbEngine_setMenuOpen(bool isOpen)
{
    s_menuOpen = isOpen;
}

bool atbEngine_enqueueAction(const BattleAction *action)
{
    BattleActor *actor;

    if ((action == NULL) || (action->actorId >= ATB_MAX_ACTORS))
    {
        return FALSE;
    }

    actor = &s_actors[action->actorId];
    if ((actor->state != ATB_STATE_READY) || ((actor->status & ATB_STATUS_KO) != 0U))
    {
        return FALSE;
    }

    if (!queuePush(action))
    {
        return FALSE;
    }

    actor->state = ATB_STATE_QUEUED;
    soundEngine_playSfx(SND_SFX_UI_CURSOR);
    return TRUE;
}

BattleOutcome atbEngine_update(void)
{
    u8 i;
    bool pauseAtb;

    if (s_outcome != ATB_OUTCOME_ONGOING)
    {
        return s_outcome;
    }

    /* En modo WAIT el ATB se congela mientras el menu esta abierto o hay animacion activa. */
    pauseAtb = (s_mode == ATB_MODE_WAIT) && (s_menuOpen || s_actionActive);

    if (!pauseAtb)
    {
        for (i = 0U; i < ATB_MAX_ACTORS; i++)
        {
            BattleActor *a = &s_actors[i];
            if ((a->maxHp == 0U) || (a->state != ATB_STATE_CHARGING))
            {
                continue;
            }

            const u16 inc = computeAtbIncrement(a);
            if (((u32)a->atbGauge + inc) >= ATB_GAUGE_MAX)
            {
                a->atbGauge = ATB_GAUGE_MAX;
                a->state = ATB_STATE_READY;
                if (a->isHero)
                {
                    soundEngine_playSfx(SND_SFX_UI_CURSOR);
                }
            }
            else
            {
                a->atbGauge = (u16)(a->atbGauge + inc);
            }
        }
    }

    /* Ejecucion secuencial de la cola FIFO. */
    if (s_actionActive)
    {
        if (s_actionTimer > 0U)
        {
            s_actionTimer--;
            if (s_actionTimer == 0U)
            {
                resolveActiveAction();
                s_actionActive = FALSE;
            }
        }
    }
    else if (queuePop(&s_activeAction))
    {
        BattleActor *a = &s_actors[s_activeAction.actorId];
        if ((a->maxHp > 0U) && ((a->status & ATB_STATUS_KO) == 0U))
        {
            /* Al empezar su turno se limpia el estado de defensa previo. */
            a->status &= (u8)(~ATB_STATUS_DEFEND);
            a->state = ATB_STATE_ACTING;
            s_actionActive = TRUE;
            s_actionTimer = ATB_ACTION_RESOLVE_FRAMES;
        }
    }

    return s_outcome;
}

const BattleActor *atbEngine_getActor(u8 slot)
{
    if (slot >= ATB_MAX_ACTORS)
    {
        return NULL;
    }
    return &s_actors[slot];
}

u8 atbEngine_getQueueCount(void)
{
    return s_queue.count;
}

BattleOutcome atbEngine_getOutcome(void)
{
    return s_outcome;
}

AtbMode atbEngine_getMode(void)
{
    return s_mode;
}
