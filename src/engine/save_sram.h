#ifndef FF6MD_SAVE_SRAM_H
#define FF6MD_SAVE_SRAM_H

#include <genesis.h>

#define SAVE_MAGIC           0x4646364DU /* "FF6M" */
#define SAVE_FORMAT_VERSION  1U
#define SAVE_MAX_SLOTS       3U
#define SAVE_FLAG_BYTES      8U          /* 64 flags de historia */
#define SAVE_PARTY_SIZE      4U
#define SAVE_SLOT_STRIDE     128U        /* Espacio reservado por slot en SRAM */

typedef struct
{
    u8  id;
    u8  level;
    u16 hp;
    u16 maxHp;
    u16 mp;
    u16 maxMp;
} SaveHeroData;

typedef struct
{
    u32          magic;
    u16          version;
    u16          mapId;
    u16          playerX;
    u16          playerY;
    u32          gil;
    u32          playTimeSec;
    u8           flags[SAVE_FLAG_BYTES];
    SaveHeroData party[SAVE_PARTY_SIZE];
    u16          checksum;   /* CRC16-CCITT calculado sobre todo el struct previo */
} SaveState;

/** Inicializa un SaveState con valores de partida nueva (sin heap). */
void saveSram_initDefault(SaveState *state);

/** Lee/escribe/borra flags de historia (0..63) en memoria de partida. */
bool saveSram_getFlag(const SaveState *state, u8 flagId);
void saveSram_setFlag(SaveState *state, u8 flagId, bool value);

/** Calcula CRC16-CCITT determinista sobre los bytes del SaveState (excluye checksum). */
u16 saveSram_computeChecksum(const SaveState *state);

/** Guarda un slot en SRAM con proteccion de interrupciones y checksum. */
bool saveSram_save(u8 slot, const SaveState *state);

/** Carga y valida magic/version/checksum desde SRAM. */
bool saveSram_load(u8 slot, SaveState *outState);

/** Indica si el slot indicado contiene una partida valida. */
bool saveSram_exists(u8 slot);

/** Borra un slot en SRAM (invalida magic/checksum). */
bool saveSram_erase(u8 slot);

#endif /* FF6MD_SAVE_SRAM_H */
