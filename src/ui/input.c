#include "ui/input.h"
#include <raylib.h>

InputCommand ui_poll_input(uint8_t current_agent_idx) {
    InputCommand cmd = {0};
    cmd.active_agent = current_agent_idx;

    if (IsKeyPressed(KEY_TAB)) {
        cmd.active_agent = (uint8_t)((current_agent_idx + 1) % MAX_AGENTS);
    } else if (IsKeyPressed(KEY_ONE)) {
        cmd.active_agent = 0;
    } else if (IsKeyPressed(KEY_TWO)) {
        cmd.active_agent = 1;
    } else if (IsKeyPressed(KEY_THREE)) {
        cmd.active_agent = 2;
    }

    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    cmd.move_dir.y -= 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  cmd.move_dir.y += 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  cmd.move_dir.x -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) cmd.move_dir.x += 1.0f;

    cmd.action_interact = IsKeyPressed(KEY_E);
    cmd.action_ability  = IsKeyPressed(KEY_Q);
    cmd.toggle_pause    = IsKeyPressed(KEY_SPACE);

    return cmd;
}

void ui_poll_planning(HeistApproach *approach, EntryPoint *entry, bool *start_heist) {
    if (IsKeyPressed(KEY_ONE))   *approach = APPROACH_GHOST;
    if (IsKeyPressed(KEY_TWO))   *approach = APPROACH_LOUD;
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))  *entry = ENTRY_WEST_ALLEY;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) *entry = ENTRY_SOUTH_DUCT;

    *start_heist = (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE));

    /* Soporte de clic en el panel lateral derecho (resolución lógica 1216x624) */
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        const float virtual_w = 1216.0f;
        const float virtual_h = 624.0f;
        float scale_x = (float)GetScreenWidth() / virtual_w;
        float scale_y = (float)GetScreenHeight() / virtual_h;
        float scale   = (scale_x < scale_y) ? scale_x : scale_y;
        float off_x   = ((float)GetScreenWidth()  - virtual_w * scale) * 0.5f;
        float off_y   = ((float)GetScreenHeight() - virtual_h * scale) * 0.5f;

        Vector2 m = GetMousePosition();
        float vx = (m.x - off_x) / scale;
        float vy = (m.y - off_y) / scale;

        const float px = 904.0f;
        const float pw = 298.0f;
        if (vx >= px && vx <= px + pw) {
            if (vy >= 84.0f && vy <= 156.0f)       *approach = APPROACH_GHOST;
            else if (vy >= 164.0f && vy <= 236.0f) *approach = APPROACH_LOUD;
            else if (vy >= 282.0f && vy <= 344.0f) *entry = ENTRY_WEST_ALLEY;
            else if (vy >= 352.0f && vy <= 414.0f) *entry = ENTRY_SOUTH_DUCT;
            else if (vy >= 530.0f && vy <= 582.0f) *start_heist = true;
        }
    }
}

bool ui_wants_restart(void) {
    return IsKeyPressed(KEY_R);
}

bool ui_wants_replay(void) {
    return IsKeyPressed(KEY_P);
}