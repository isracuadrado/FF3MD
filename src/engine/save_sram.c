#include "save_sram.h"
#include <sram.h>

static u16 crc16Update(u16 crc, u8 data)
{
    u8 i;
    crc ^= (u16)((u16)data << 8);
    for (i = 0U; i < 8U; i++)
    {
        if (crc & 0x8000U)
        {
            crc = (u16)((crc << 1) ^ 0x1021U);
        }
        else
        {
            crc = (u16)(crc << 1);
        }
    }
    return crc;
}

static u32 slotOffset(u8 slot)
{
    return (u32)slot * SAVE_SLOT_STRIDE;
}

void saveSram_initDefault(SaveState *state)
{
    u8 i;
    if (state == NULL)
    {
        return;
    }

    state->magic = SAVE_MAGIC;
    state->version = SAVE_FORMAT_VERSION;
    state->mapId = 0U;
    state->playerX = 15U;
    state->playerY = 17U;
    state->gil = 100U;
    state->playTimeSec = 0U;

    for (i = 0U; i < SAVE_FLAG_BYTES; i++)
    {
        state->flags[i] = 0U;
    }

    for (i = 0U; i < SAVE_PARTY_SIZE; i++)
    {
        state->party[i].id = i;
        state->party[i].level = 1U;
        state->party[i].hp = 48U;
        state->party[i].maxHp = 48U;
        state->party[i].mp = 16U;
        state->party[i].maxMp = 16U;
    }

    state->checksum = saveSram_computeChecksum(state);
}

bool saveSram_getFlag(const SaveState *state, u8 flagId)
{
    if ((state == NULL) || (flagId >= (SAVE_FLAG_BYTES * 8U)))
    {
        return FALSE;
    }
    return (state->flags[flagId >> 3] & (u8)(1U << (flagId & 7U))) != 0U;
}

void saveSram_setFlag(SaveState *state, u8 flagId, bool value)
{
    u8 mask;
    if ((state == NULL) || (flagId >= (SAVE_FLAG_BYTES * 8U)))
    {
        return;
    }
    mask = (u8)(1U << (flagId & 7U));
    if (value)
    {
        state->flags[flagId >> 3] |= mask;
    }
    else
    {
        state->flags[flagId >> 3] &= (u8)(~mask);
    }
}

u16 saveSram_computeChecksum(const SaveState *state)
{
    const u8 *bytes = (const u8 *)state;
    const u32 len = (u32)(sizeof(SaveState) - sizeof(u16));
    u16 crc = 0xFFFFU;
    u32 i;

    if (state == NULL)
    {
        return 0U;
    }

    for (i = 0U; i < len; i++)
    {
        crc = crc16Update(crc, bytes[i]);
    }
    return crc;
}

bool saveSram_save(u8 slot, const SaveState *state)
{
    SaveState localCopy;
    const u8 *bytes;
    u32 base;
    u32 i;

    if ((slot >= SAVE_MAX_SLOTS) || (state == NULL) || (sizeof(SaveState) > SAVE_SLOT_STRIDE))
    {
        return FALSE;
    }

    localCopy = *state;
    localCopy.magic = SAVE_MAGIC;
    localCopy.version = SAVE_FORMAT_VERSION;
    localCopy.checksum = saveSram_computeChecksum(&localCopy);

    bytes = (const u8 *)&localCopy;
    base = slotOffset(slot);

    /* Deshabilita interrupciones mientras la SRAM sustituye la ROM superior (>2 MB). */
    SYS_disableInts();
    SRAM_enable();
    for (i = 0U; i < sizeof(SaveState); i++)
    {
        SRAM_writeByte(base + i, bytes[i]);
    }
    SRAM_disable();
    SYS_enableInts();

    return TRUE;
}

bool saveSram_load(u8 slot, SaveState *outState)
{
    SaveState localCopy;
    u8 *bytes = (u8 *)&localCopy;
    u32 base;
    u32 i;

    if ((slot >= SAVE_MAX_SLOTS) || (outState == NULL) || (sizeof(SaveState) > SAVE_SLOT_STRIDE))
    {
        return FALSE;
    }

    base = slotOffset(slot);

    SYS_disableInts();
    SRAM_enableRO();
    for (i = 0U; i < sizeof(SaveState); i++)
    {
        bytes[i] = SRAM_readByte(base + i);
    }
    SRAM_disable();
    SYS_enableInts();

    if ((localCopy.magic != SAVE_MAGIC) ||
        (localCopy.version != SAVE_FORMAT_VERSION) ||
        (localCopy.checksum != saveSram_computeChecksum(&localCopy)))
    {
        return FALSE;
    }

    *outState = localCopy;
    return TRUE;
}

bool saveSram_exists(u8 slot)
{
    SaveState tmp;
    return saveSram_load(slot, &tmp);
}

bool saveSram_erase(u8 slot)
{
    u32 base;
    u32 i;

    if (slot >= SAVE_MAX_SLOTS)
    {
        return FALSE;
    }

    base = slotOffset(slot);

    SYS_disableInts();
    SRAM_enable();
    for (i = 0U; i < sizeof(SaveState); i++)
    {
        SRAM_writeByte(base + i, 0x00U);
    }
    SRAM_disable();
    SYS_enableInts();

    return TRUE;
}
