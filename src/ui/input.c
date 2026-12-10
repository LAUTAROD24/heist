#include "ui/input.h"
#include <raylib.h>

InputCommand ui_poll_input(uint8_t current_agent_idx) {
    InputCommand cmd = {0};
    cmd.active_agent = current_agent_idx;

    /* Cambio de agente activo con TAB o teclas 1 / 2 */
    if (IsKeyPressed(KEY_TAB)) {
        cmd.active_agent = (uint8_t)((current_agent_idx + 1) % MAX_AGENTS);
    } else if (IsKeyPressed(KEY_ONE)) {
        cmd.active_agent = 0;
    } else if (IsKeyPressed(KEY_TWO)) {
        cmd.active_agent = 1;
    }

    /* Movimiento direccional WASD / Flechas */
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    cmd.move_dir.y -= 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  cmd.move_dir.y += 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  cmd.move_dir.x -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) cmd.move_dir.x += 1.0f;

    /* Interacción (abrir/cerrar puertas) y Pausa Táctica */
    cmd.action_interact = IsKeyPressed(KEY_E);
    cmd.toggle_pause    = IsKeyPressed(KEY_SPACE);

    return cmd;
}

bool ui_wants_restart(void) {
    return IsKeyPressed(KEY_R);
}

bool ui_wants_replay(void) {
    return IsKeyPressed(KEY_P);
}