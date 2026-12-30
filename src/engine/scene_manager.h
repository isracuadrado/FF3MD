#ifndef FF6MD_SCENE_MANAGER_H
#define FF6MD_SCENE_MANAGER_H

#include <genesis.h>

typedef enum
{
    SCENE_TITLE = 0,
    SCENE_MAP,
    SCENE_BATTLE,
    SCENE_MENU,
    SCENE_COUNT,
    SCENE_NONE = 0xFF
} SceneId;

/**
 * Contrato de escena SGDK (estatico, sin asignacion dinamica).
 * Ninguna escena debe llamar a SPR_update() ni SYS_doVBlankProcess() en su update().
 */
typedef struct
{
    const char *name;
    void (*enter)(void);
    void (*update)(u16 pad, u16 padPressed);
    void (*exit)(void);
} SceneVTable;

/** Inicializa el gestor con VTables por defecto y entra en initialScene. */
void sceneManager_init(SceneId initialScene);

/** Registra o sustituye una escena en tiempo de inicializacion (sin heap). */
void sceneManager_register(SceneId id, const SceneVTable *vtable);

/** Solicita una transicion diferida segura al final del tick actual. */
void sceneManager_request(SceneId nextScene);

/** Ejecuta el update de la escena activa y aplica transiciones pendientes. */
void sceneManager_update(u16 pad, u16 padPressed);

/** Devuelve el identificador de la escena activa. */
SceneId sceneManager_current(void);

#endif /* FF6MD_SCENE_MANAGER_H */
