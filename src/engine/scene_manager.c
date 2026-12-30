#include "scene_manager.h"
#include "../audio/sound_engine.h"

#define SCENE_FADE_FRAMES 12U

static const SceneVTable *s_vtables[SCENE_COUNT];
static SceneId s_currentScene = SCENE_NONE;
static SceneId s_pendingScene = SCENE_NONE;
static u32 s_sceneFrames = 0U;
static char s_frameText[12];

static void resetVdpAndSprites(void)
{
    SPR_reset();

    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    VDP_clearPlane(WINDOW, TRUE);

    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_B, 0);

    VDP_setWindowVPos(FALSE, 0);
    VDP_setWindowHPos(FALSE, 0);

    VDP_setScreenWidth320();
    VDP_setTextPlane(BG_A);
    VDP_setTextPalette(PAL0);
}

static void applyBasePalettes(u32 bgColor24, u32 accentColor24)
{
    /* Mapa CRAM (ver vdp-memory-map.md):
     * PAL0: UI/texto | PAL1: escenario | PAL2: heroes | PAL3: enemigos/NPCs */
    PAL_setColor(0,  RGB24_TO_VDPCOLOR(bgColor24));
    PAL_setColor(15, RGB24_TO_VDPCOLOR(0xFFFFFF));

    PAL_setColor(16 + 1, RGB24_TO_VDPCOLOR(accentColor24));
    PAL_setColor(32 + 1, RGB24_TO_VDPCOLOR(0x496DDB));
    PAL_setColor(48 + 1, RGB24_TO_VDPCOLOR(0xDB4949));
}

static void drawFrameCounter(u16 x, u16 y)
{
    if ((s_sceneFrames % 6U) == 0U)
    {
        uintToStr(s_sceneFrames, s_frameText, 8);
        VDP_drawText(s_frameText, x, y);
    }
}

/* --- Escena por defecto: TITLE --- */
static void titleEnter(void)
{
    applyBasePalettes(0x001028, 0x244992);
    VDP_drawText("FF6-MD HOMEBREW",       12,  7);
    VDP_drawText("SCENE: TITLE",          14, 10);
    VDP_drawText("PRESS START -> MAP",    11, 14);
    VDP_drawText("FRAME:",                11, 19);
}

static void titleUpdate(u16 pad, u16 padPressed)
{
    (void)pad;
    drawFrameCounter(18, 19);
    if (padPressed & BUTTON_START)
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
        sceneManager_request(SCENE_MAP);
    }
}

/* --- Escena por defecto: MAP --- */
static void mapEnter(void)
{
    applyBasePalettes(0x002418, 0x249249);
    VDP_drawText("SCENE: MAP (BG_B/BG_A)", 8,  6);
    VDP_drawText("D-PAD : STEP SFX",      11, 11);
    VDP_drawText("A     : BATTLE",        11, 13);
    VDP_drawText("START : MENU",          11, 15);
    VDP_drawText("B     : TITLE",         11, 17);
    VDP_drawText("FRAME:",                11, 21);
}

static void mapUpdate(u16 pad, u16 padPressed)
{
    drawFrameCounter(18, 21);
    if (pad & (BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT))
    {
        soundEngine_playSfx(SND_SFX_STEP);
    }
    if (padPressed & BUTTON_A)
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
        sceneManager_request(SCENE_BATTLE);
    }
    else if (padPressed & BUTTON_START)
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
        sceneManager_request(SCENE_MENU);
    }
    else if (padPressed & BUTTON_B)
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
        sceneManager_request(SCENE_TITLE);
    }
}

/* --- Escena por defecto: BATTLE --- */
static void battleEnter(void)
{
    applyBasePalettes(0x240010, 0x922424);
    VDP_drawText("SCENE: BATTLE (ATB)",   10,  6);
    VDP_drawText("A     : HIT SFX",       11, 12);
    VDP_drawText("START : MAP",           11, 14);
    VDP_drawText("B     : TITLE",         11, 16);
    VDP_drawText("FRAME:",                11, 21);
}

static void battleUpdate(u16 pad, u16 padPressed)
{
    (void)pad;
    drawFrameCounter(18, 21);
    if (padPressed & BUTTON_A)
    {
        soundEngine_playSfx(SND_SFX_HIT);
    }
    else if (padPressed & BUTTON_START)
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
        sceneManager_request(SCENE_MAP);
    }
    else if (padPressed & BUTTON_B)
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
        sceneManager_request(SCENE_TITLE);
    }
}

/* --- Escena por defecto: MENU --- */
static void menuEnter(void)
{
    applyBasePalettes(0x000049, 0x496DDB);
    VDP_drawText("SCENE: MENU (WINDOW)",  10,  6);
    VDP_drawText("A       : CURSOR SFX",  10, 12);
    VDP_drawText("START/B : MAP",         10, 14);
    VDP_drawText("FRAME:",                11, 21);
}

static void menuUpdate(u16 pad, u16 padPressed)
{
    (void)pad;
    drawFrameCounter(18, 21);
    if (padPressed & BUTTON_A)
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
    }
    else if (padPressed & (BUTTON_START | BUTTON_B))
    {
        soundEngine_playSfx(SND_SFX_UI_CURSOR);
        sceneManager_request(SCENE_MAP);
    }
}

static const SceneVTable s_defaultTitle  = { "TITLE",  titleEnter,  titleUpdate,  NULL };
static const SceneVTable s_defaultMap    = { "MAP",    mapEnter,    mapUpdate,    NULL };
static const SceneVTable s_defaultBattle = { "BATTLE", battleEnter, battleUpdate, NULL };
static const SceneVTable s_defaultMenu   = { "MENU",   menuEnter,   menuUpdate,   NULL };

static void performTransition(SceneId nextScene, bool withFade)
{
    if ((u16)nextScene >= (u16)SCENE_COUNT)
    {
        return;
    }

    soundEngine_beginTransition();

    if (withFade)
    {
        PAL_fadeOutAll(SCENE_FADE_FRAMES, FALSE);
    }

    if ((s_currentScene != SCENE_NONE) &&
        (s_vtables[s_currentScene] != NULL) &&
        (s_vtables[s_currentScene]->exit != NULL))
    {
        s_vtables[s_currentScene]->exit();
    }

    resetVdpAndSprites();

    s_currentScene = nextScene;
    s_sceneFrames = 0U;

    if ((s_vtables[s_currentScene] != NULL) &&
        (s_vtables[s_currentScene]->enter != NULL))
    {
        s_vtables[s_currentScene]->enter();
    }

    soundEngine_endTransition();
}

void sceneManager_init(SceneId initialScene)
{
    s_vtables[SCENE_TITLE]  = &s_defaultTitle;
    s_vtables[SCENE_MAP]    = &s_defaultMap;
    s_vtables[SCENE_BATTLE] = &s_defaultBattle;
    s_vtables[SCENE_MENU]   = &s_defaultMenu;

    s_currentScene = SCENE_NONE;
    s_pendingScene = SCENE_NONE;
    s_sceneFrames = 0U;

    performTransition(initialScene, FALSE);
}

void sceneManager_register(SceneId id, const SceneVTable *vtable)
{
    if (((u16)id >= (u16)SCENE_COUNT) || (vtable == NULL))
    {
        return;
    }
    s_vtables[id] = vtable;
}

void sceneManager_request(SceneId nextScene)
{
    if ((u16)nextScene < (u16)SCENE_COUNT)
    {
        s_pendingScene = nextScene;
    }
}

void sceneManager_update(u16 pad, u16 padPressed)
{
    if ((s_currentScene != SCENE_NONE) &&
        (s_vtables[s_currentScene] != NULL) &&
        (s_vtables[s_currentScene]->update != NULL))
    {
        s_vtables[s_currentScene]->update(pad, padPressed);
    }

    s_sceneFrames++;

    if (s_pendingScene != SCENE_NONE)
    {
        const SceneId next = s_pendingScene;
        s_pendingScene = SCENE_NONE;
        performTransition(next, TRUE);
    }
}

SceneId sceneManager_current(void)
{
    return s_currentScene;
}
