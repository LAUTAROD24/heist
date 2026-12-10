#include "core/simulation.h"
#include "ui/input.h"
#include "ui/render.h"
#include <raylib.h>

int main(void) {
    const int screen_width  = 24 * (int)TILE_SIZE;      /* 768 px */
    const int screen_height = 16 * (int)TILE_SIZE + 68; /* 580 px con HUD inferior */

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(screen_width, screen_height, "Tactical Heist 2D - MVP v0.1");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetWindowMinSize(640, 480);
    SetTargetFPS(FIXED_FPS);

    WorldState world;
    const uint32_t default_seed = 1337;
    sim_init_level_one(&world, default_seed);

    float accumulator = 0.0f;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11)) {
            ToggleFullscreen();
        }

        float frame_dt = GetFrameTime();
        if (frame_dt > 0.25f) frame_dt = 0.25f;

        if (ui_wants_restart()) {
            world.mode = SIM_RUNNING;
            sim_init_level_one(&world, default_seed);
            accumulator = 0.0f;
        } else if (ui_wants_replay()) {
            sim_enter_replay(&world);
            accumulator = 0.0f;
        }

        InputCommand cmd = ui_poll_input(world.active_agent_idx);

        if (cmd.toggle_pause && world.mode != SIM_REPLAY) {
            sim_step(&world, &cmd, FIXED_DT);
            cmd.toggle_pause = false;
        }

        if (world.mode == SIM_RUNNING || world.mode == SIM_REPLAY) {
            accumulator += frame_dt;
            while (accumulator >= FIXED_DT) {
                sim_step(&world, &cmd, FIXED_DT);
                cmd.action_interact = false;
                accumulator -= FIXED_DT;
            }
        }

        ui_render(&world);
    }

    CloseWindow();
    return 0;
}