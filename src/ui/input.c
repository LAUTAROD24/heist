#include "ui/input.h"
#include "core/simulation.h"
#include <raylib.h>

InputCommand ui_poll_input(uint8_t current_agent_idx) {
    InputCommand cmd = {0};

    if (IsKeyPressed(KEY_ONE)) {
        cmd.active_agent = 0;
    } else if (IsKeyPressed(KEY_TWO)) {
        cmd.active_agent = 1;
    } else if (IsKeyPressed(KEY_THREE)) {
        cmd.active_agent = 2;
    } else if (IsKeyPressed(KEY_FOUR)) {
        cmd.active_agent = 3;
    } else if (IsKeyPressed(KEY_TAB)) {
        cmd.active_agent = (uint8_t)((current_agent_idx + 1) % MAX_AGENTS);
    } else {
        cmd.active_agent = current_agent_idx;
    }

    float mx = 0.0f;
    float my = 0.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  mx -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) mx += 1.0f;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    my -= 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  my += 1.0f;

    cmd.move_dir        = (Vec2){mx, my};
    cmd.action_interact = IsKeyPressed(KEY_E);
    cmd.action_ability  = IsKeyPressed(KEY_Q);
    cmd.action_decoy    = IsKeyPressed(KEY_F);
    cmd.toggle_follow   = IsKeyPressed(KEY_X);
    cmd.toggle_pause    = IsKeyPressed(KEY_SPACE);

    return cmd;
}

void ui_poll_planning(HeistApproach *approach, EntryPoint *entry, bool *start_heist) {
    if (IsKeyPressed(KEY_ONE)) {
        *approach = APPROACH_GHOST;
    } else if (IsKeyPressed(KEY_TWO)) {
        *approach = APPROACH_LOUD;
    }

    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT)) {
        *entry = ENTRY_WEST_ALLEY;
    } else if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) {
        *entry = ENTRY_SOUTH_DUCT;
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        *start_heist = true;
    }
}

bool ui_wants_restart(void) {
    return IsKeyPressed(KEY_R);
}

bool ui_wants_replay(void) {
    return IsKeyPressed(KEY_P);
}