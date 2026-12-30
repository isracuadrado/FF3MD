#include "ui_text.h"
#include "../audio/sound_engine.h"

static bool s_active = FALSE;
static bool s_lineComplete = FALSE;
static const char *s_speaker = NULL;
static const char *s_message = NULL;
static u16 s_msgPos = 0U;
static u16 s_curCol = 0U;
static u16 s_curRow = 0U;
static u8 s_delay = 0U;
static char s_charBuf[2];

static void drawBoxFrame(void)
{
    u16 x;
    u16 y;
    const u16 top = UI_TEXT_WIN_ROW;
    const u16 bot = UI_TEXT_WIN_ROW + 5U;

    VDP_clearPlane(WINDOW, TRUE);
    VDP_setTextPalette(PAL0);

    for (x = 1U; x <= UI_TEXT_BOX_WIDTH; x++)
    {
        VDP_drawTextBG(WINDOW, "-", x, top);
        VDP_drawTextBG(WINDOW, "-", x, bot);
    }
    for (y = top + 1U; y < bot; y++)
    {
        VDP_drawTextBG(WINDOW, "|", 1U, y);
        VDP_drawTextBG(WINDOW, "|", UI_TEXT_BOX_WIDTH, y);
    }

    VDP_drawTextBG(WINDOW, "+", 1U, top);
    VDP_drawTextBG(WINDOW, "+", UI_TEXT_BOX_WIDTH, top);
    VDP_drawTextBG(WINDOW, "+", 1U, bot);
    VDP_drawTextBG(WINDOW, "+", UI_TEXT_BOX_WIDTH, bot);

    if ((s_speaker != NULL) && (s_speaker[0] != '\0'))
    {
        VDP_drawTextBG(WINDOW, s_speaker, 3U, top);
    }

    VDP_setWindowVPos(TRUE, UI_TEXT_WIN_ROW);
}

static void drawNextChar(void)
{
    char ch;

    if (s_message == NULL)
    {
        s_lineComplete = TRUE;
        return;
    }

    ch = s_message[s_msgPos];
    if (ch == '\0')
    {
        s_lineComplete = TRUE;
        VDP_drawTextBG(WINDOW, "v", UI_TEXT_BOX_WIDTH - 2U, UI_TEXT_WIN_ROW + 4U);
        return;
    }

    s_msgPos++;

    if (ch == '\n')
    {
        s_curCol = 0U;
        s_curRow++;
        if (s_curRow >= UI_TEXT_MAX_LINES)
        {
            s_lineComplete = TRUE;
            VDP_drawTextBG(WINDOW, "v", UI_TEXT_BOX_WIDTH - 2U, UI_TEXT_WIN_ROW + 4U);
        }
        return;
    }

    if (s_curCol >= UI_TEXT_MAX_COLS - 1U)
    {
        s_curCol = 0U;
        s_curRow++;
        if (s_curRow >= UI_TEXT_MAX_LINES)
        {
            s_msgPos--;
            s_lineComplete = TRUE;
            VDP_drawTextBG(WINDOW, "v", UI_TEXT_BOX_WIDTH - 2U, UI_TEXT_WIN_ROW + 4U);
            return;
        }
    }

    s_charBuf[0] = ch;
    s_charBuf[1] = '\0';
    VDP_drawTextBG(WINDOW, s_charBuf, 2U + s_curCol, UI_TEXT_WIN_ROW + 1U + s_curRow);
    s_curCol++;
}

void uiText_init(void)
{
    s_active = FALSE;
    s_lineComplete = FALSE;
    s_speaker = NULL;
    s_message = NULL;
    s_msgPos = 0U;
    s_curCol = 0U;
    s_curRow = 0U;
    s_delay = 0U;
    s_charBuf[0] = '\0';
    s_charBuf[1] = '\0';

    VDP_setWindowVPos(FALSE, 0);
}

void uiText_open(const char *speaker, const char *message)
{
    if (message == NULL)
    {
        return;
    }

    s_speaker = speaker;
    s_message = message;
    s_msgPos = 0U;
    s_curCol = 0U;
    s_curRow = 0U;
    s_delay = 0U;
    s_lineComplete = FALSE;
    s_active = TRUE;

    drawBoxFrame();
    soundEngine_playSfx(SND_SFX_UI_CURSOR);
}

void uiText_update(u16 padPressed)
{
    if (!s_active)
    {
        return;
    }

    if (s_lineComplete)
    {
        if (padPressed & (BUTTON_A | BUTTON_B | BUTTON_START))
        {
            soundEngine_playSfx(SND_SFX_UI_CURSOR);
            if ((s_message != NULL) && (s_message[s_msgPos] != '\0'))
            {
                /* Siguiente pagina del mismo dialogo. */
                s_curCol = 0U;
                s_curRow = 0U;
                s_lineComplete = FALSE;
                drawBoxFrame();
            }
            else
            {
                uiText_close();
            }
        }
        return;
    }

    /* Permite completar instantaneamente la pagina actual pulsando A o B. */
    if (padPressed & (BUTTON_A | BUTTON_B))
    {
        while (!s_lineComplete)
        {
            drawNextChar();
        }
        return;
    }

    if (s_delay > 0U)
    {
        s_delay--;
        return;
    }

    drawNextChar();
    s_delay = UI_TEXT_CHAR_DELAY;
}

void uiText_close(void)
{
    s_active = FALSE;
    s_lineComplete = FALSE;
    VDP_clearPlane(WINDOW, TRUE);
    VDP_setWindowVPos(FALSE, 0);
}

bool uiText_isActive(void)
{
    return s_active;
}
