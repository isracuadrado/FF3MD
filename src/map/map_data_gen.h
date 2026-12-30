#ifndef FF6MD_MAP_DATA_GEN_H
#define FF6MD_MAP_DATA_GEN_H

#include <genesis.h>

#define MT_FLAG_SOLID     0x01U
#define MT_FLAG_ENCOUNTER 0x02U
#define MT_FLAG_TRIGGER   0x04U
#define MT_FLAG_WATER     0x08U

typedef struct
{
    u16 tiles[4];   /* Indices de tiles 8x8: [TL, TR, BL, BR] */
    u8  palette;    /* Subpaleta CRAM (0..3) */
    u8  flags;      /* Bitmask MT_FLAG_* */
} MetatileDef;

typedef struct
{
    u16 x;          /* Coordenada en metatiles 16x16 */
    u16 y;
    u16 eventId;    /* Id de evento o dialogo */
    u8  kind;       /* 0 = dialogo/cartel, 1 = puerta, 2 = batalla */
    u8  reserved;
} MapTrigger;

typedef struct
{
    const char        *id;
    u16                width;       /* Ancho en metatiles 16x16 */
    u16                height;      /* Alto en metatiles 16x16 */
    u16                spawnX;
    u16                spawnY;
    u16                metatileCount;
    const MetatileDef *metatiles;
    const u8          *cells;
    u16                triggerCount;
    const MapTrigger  *triggers;
} MapAsset;

extern const MapAsset g_village_demo;

#endif /* FF6MD_MAP_DATA_GEN_H */
