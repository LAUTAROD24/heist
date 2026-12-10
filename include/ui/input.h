#ifndef UI_INPUT_H
#define UI_INPUT_H

#include "core/types.h"

/* Captura teclado en el cuadro actual y construye un InputCommand normalizado */
InputCommand ui_poll_input(uint8_t current_agent_idx);

/* Teclas de control global de sesión (reinicio de nivel y disparo de Replay) */
bool ui_wants_restart(void);
bool ui_wants_replay(void);

#endif /* UI_INPUT_H */