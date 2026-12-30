#include "map_engine.h"

/* Estado estatico del streamer de metatiles 16x16 (sin heap). */
static const MapAsset *s_map = NULL;
static s16 s_camX = 0;
static s16 s_camY = 0;
static s16 s_lastMtX = -1000;
static s16 s_lastMtY = -1000;

static s16 clampS16(s16 val, s16 lo, s16 hi)
{
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

static void drawMetatile16(s16 mtX, s16 mtY)
{
    u8 mtId;
    const MetatileDef *mt;
    u16 tx;
    u16 ty;
    u16 pal;

    if (s_map == NULL)
    {
        return;
    }
    if ((mtX < 0) || (mtY < 0) || (mtX >= (s16)s_map->width) || (mtY >= (s16)s_map->height))
    {
        return;
    }

    mtId = s_map->cells[(u32)mtY * (u32)s_map->width + (u32)mtX];
    if (mtId >= s_map->metatileCount)
    {
        return;
    }

    mt = &s_map->metatiles[mtId];
    pal = mt->palette;
    tx = (u16)((mtX * 2) & 63);
    ty = (u16)((mtY * 2) & 31);

    VDP_setTileMapXY(BG_B, TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, mt->tiles[0]), tx,     ty);
    VDP_setTileMapXY(BG_B, TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, mt->tiles[1]), tx + 1, ty);
    VDP_setTileMapXY(BG_B, TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, mt->tiles[2]), tx,     ty + 1);
    VDP_setTileMapXY(BG_B, TILE_ATTR_FULL(pal, FALSE, FALSE, FALSE, mt->tiles[3]), tx + 1, ty + 1);
}

static void streamColumn(s16 mtX, s16 mtYStart, s16 mtYEnd)
{
    s16 y;
    for (y = mtYStart; y <= mtYEnd; y++)
    {
        drawMetatile16(mtX, y);
    }
}

static void streamRow(s16 mtY, s16 mtXStart, s16 mtXEnd)
{
    s16 x;
    for (x = mtXStart; x <= mtXEnd; x++)
    {
        drawMetatile16(x, mtY);
    }
}

void mapEngine_load(const MapAsset *map)
{
    s16 maxCamX;
    s16 maxCamY;
    s16 startX;
    s16 startY;
    s16 y;

    s_map = map;
    s_lastMtX = -1000;
    s_lastMtY = -1000;

    if (s_map == NULL)
    {
        return;
    }

    maxCamX = (s16)(s_map->width * MAP_METATILE_PX - MAP_VIEWPORT_MT_W * MAP_METATILE_PX);
    maxCamY = (s16)(s_map->height * MAP_METATILE_PX - MAP_VIEWPORT_MT_H * MAP_METATILE_PX);
    if (maxCamX < 0) maxCamX = 0;
    if (maxCamY < 0) maxCamY = 0;

    s_camX = clampS16((s16)(s_map->spawnX * MAP_METATILE_PX - 160), 0, maxCamX);
    s_camY = clampS16((s16)(s_map->spawnY * MAP_METATILE_PX - 112), 0, maxCamY);

    startX = (s16)(s_camX / MAP_METATILE_PX);
    startY = (s16)(s_camY / MAP_METATILE_PX);

    for (y = startY; y <= startY + MAP_VIEWPORT_MT_H + MAP_STREAM_MARGIN_MT; y++)
    {
        streamRow(y, startX, startX + MAP_VIEWPORT_MT_W + MAP_STREAM_MARGIN_MT);
    }

    s_lastMtX = startX;
    s_lastMtY = startY;

    VDP_setHorizontalScroll(BG_B, -s_camX);
    VDP_setVerticalScroll(BG_B, s_camY);
}

void mapEngine_setCamera(s16 camX, s16 camY)
{
    s16 maxCamX;
    s16 maxCamY;
    s16 curMtX;
    s16 curMtY;
    s16 dx;
    s16 dy;
    s16 visEndX;
    s16 visEndY;

    if (s_map == NULL)
    {
        return;
    }

    maxCamX = (s16)(s_map->width * MAP_METATILE_PX - MAP_VIEWPORT_MT_W * MAP_METATILE_PX);
    maxCamY = (s16)(s_map->height * MAP_METATILE_PX - MAP_VIEWPORT_MT_H * MAP_METATILE_PX);
    if (maxCamX < 0) maxCamX = 0;
    if (maxCamY < 0) maxCamY = 0;

    s_camX = clampS16(camX, 0, maxCamX);
    s_camY = clampS16(camY, 0, maxCamY);

    curMtX = (s16)(s_camX / MAP_METATILE_PX);
    curMtY = (s16)(s_camY / MAP_METATILE_PX);
    dx = (s16)(curMtX - s_lastMtX);
    dy = (s16)(curMtY - s_lastMtY);

    visEndX = (s16)(curMtX + MAP_VIEWPORT_MT_W + MAP_STREAM_MARGIN_MT);
    visEndY = (s16)(curMtY + MAP_VIEWPORT_MT_H + MAP_STREAM_MARGIN_MT);

    /* Streaming incremental: solo actualiza columnas/filas que entran al viewport. */
    if ((dx > 2) || (dx < -2) || (dy > 2) || (dy < -2))
    {
        s16 y;
        for (y = curMtY; y <= visEndY; y++)
        {
            streamRow(y, curMtX, visEndX);
        }
    }
    else
    {
        if (dx > 0)
        {
            s16 c;
            for (c = 1; c <= dx; c++)
            {
                streamColumn((s16)(s_lastMtX + MAP_VIEWPORT_MT_W + c), curMtY, visEndY);
            }
        }
        else if (dx < 0)
        {
            s16 c;
            for (c = dx; c < 0; c++)
            {
                streamColumn((s16)(s_lastMtX + c), curMtY, visEndY);
            }
        }

        if (dy > 0)
        {
            s16 r;
            for (r = 1; r <= dy; r++)
            {
                streamRow((s16)(s_lastMtY + MAP_VIEWPORT_MT_H + r), curMtX, visEndX);
            }
        }
        else if (dy < 0)
        {
            s16 r;
            for (r = dy; r < 0; r++)
            {
                streamRow((s16)(s_lastMtY + r), curMtX, visEndX);
            }
        }
    }

    s_lastMtX = curMtX;
    s_lastMtY = curMtY;

    VDP_setHorizontalScroll(BG_B, -s_camX);
    VDP_setVerticalScroll(BG_B, s_camY);
}

u8 mapEngine_getFlags(s16 mtX, s16 mtY)
{
    u8 mtId;
    if (s_map == NULL)
    {
        return MT_FLAG_SOLID;
    }
    if ((mtX < 0) || (mtY < 0) || (mtX >= (s16)s_map->width) || (mtY >= (s16)s_map->height))
    {
        return MT_FLAG_SOLID;
    }
    mtId = s_map->cells[(u32)mtY * (u32)s_map->width + (u32)mtX];
    if (mtId >= s_map->metatileCount)
    {
        return MT_FLAG_SOLID;
    }
    return s_map->metatiles[mtId].flags;
}

bool mapEngine_isSolidPixel(s16 worldX, s16 worldY)
{
    if ((worldX < 0) || (worldY < 0))
    {
        return TRUE;
    }
    return (mapEngine_getFlags((s16)(worldX / MAP_METATILE_PX),
                               (s16)(worldY / MAP_METATILE_PX)) & MT_FLAG_SOLID) != 0U;
}

const MapTrigger *mapEngine_findTrigger(u16 mtX, u16 mtY)
{
    u16 i;
    if (s_map == NULL)
    {
        return NULL;
    }
    for (i = 0U; i < s_map->triggerCount; i++)
    {
        if ((s_map->triggers[i].x == mtX) && (s_map->triggers[i].y == mtY))
        {
            return &s_map->triggers[i];
        }
    }
    return NULL;
}

const MapAsset *mapEngine_current(void)
{
    return s_map;
}
