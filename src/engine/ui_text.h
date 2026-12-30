#ifndef FF6MD_UI_TEXT_H
#define FF6MD_UI_TEXT_H

#include <genesis.h>

#define UI_TEXT_WIN_ROW      21U
#define UI_TEXT_BOX_WIDTH    38U
#define UI_TEXT_MAX_COLS     36U
#define UI_TEXT_MAX_LINES    3U
#define UI_TEXT_CHAR_DELAY   2U

/** Inicializa el subsistema de dialogos sobre el plano WINDOW (PAL0). */
void uiText_init(void);

/** Abre una caja de dialogo con efecto maquina de escribir (sin heap). */
void uiText_open(const char *speaker, const char *message);

/** Actualiza el avance de texto y gestiona A/B/START para completar o cerrar. */
void uiText_update(u16 padPressed);

/** Cierra el cuadro de dialogo y oculta el plano WINDOW. */
void uiText_close(void);

/** Indica si hay un dialogo visible en pantalla. */
bool uiText_isActive(void);

#endif /* FF6MD_UI_TEXT_H */
