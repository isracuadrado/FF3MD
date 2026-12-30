#ifndef FF6MD_MAP_ENGINE_H
#define FF6MD_MAP_ENGINE_H

#include <genesis.h>
#include "map_data_gen.h"

#define MAP_METATILE_PX      16
#define MAP_VIEWPORT_MT_W    20
#define MAP_VIEWPORT_MT_H    14
#define MAP_STREAM_MARGIN_MT 1

/** Inicializa el motor con un MapAsset estatico y realiza el llenado inicial de BG_B. */
void mapEngine_load(const MapAsset *map);

/** Actualiza el streaming incremental de filas/columnas 16x16 en BG_B segun la camara. */
void mapEngine_setCamera(s16 camX, s16 camY);

/** Devuelve flags de colision/encuentro/trigger del metatile indicado. */
u8 mapEngine_getFlags(s16 mtX, s16 mtY);

/** Comprueba si una posicion en pixeles del mundo esta bloqueada. */
bool mapEngine_isSolidPixel(s16 worldX, s16 worldY);

/** Busca un trigger en (mtX, mtY). Devuelve NULL si no hay ninguno. */
const MapTrigger *mapEngine_findTrigger(u16 mtX, u16 mtY);

/** Devuelve el mapa cargado actualmente (o NULL). */
const MapAsset *mapEngine_current(void);

#endif /* FF6MD_MAP_ENGINE_H */
