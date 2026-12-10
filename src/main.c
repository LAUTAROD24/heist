#include "core/simulation.h"
#include "ui/audio.h"
#include "ui/input.h"
#include "ui/render.h"
#include <raylib.h>

int main(void) {
    const int screen_width  = 28 * (int)TILE_SIZE + 320;
    const int screen_height = 18 * (int)TILE_SIZE + 48;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(screen_width, screen_height, "Tactical Heist 2D - The Vault Job");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetWindowMinSize(840, 460);
    SetTargetFPS(FIXED_FPS);

    ui_audio_init();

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
            world.mode = SIM_PLANNING;
            sim_init_level(&world, world.level_id, default_seed);
            accumulator = 0.0f;
        } else if (ui_wants_replay()) {
            sim_enter_replay(&world);
            accumulator = 0.0f;
        } else if (world.mode == SIM_VICTORY && IsKeyPressed(KEY_N)) {
            sim_advance_next_level(&world);
            accumulator = 0.0f;
        }

        if (world.mode == SIM_PLANNING) {
            HeistApproach approach = world.approach;
            EntryPoint    entry    = world.entry;
            bool          start    = false;

            ui_poll_planning(&approach, &entry, &start);
            sim_set_plan(&world, approach, entry);
            if (start) {
                sim_begin_heist(&world);
                ui_audio_play_sfx(SFX_DOOR);
                accumulator = 0.0f;
            }
        } else {
            InputCommand cmd = ui_poll_input(world.active_agent_idx);

            if (cmd.toggle_pause && world.mode != SIM_REPLAY) {
                sim_step(&world, &cmd, FIXED_DT);
                cmd.toggle_pause = false;
            }

            if (world.mode == SIM_RUNNING || world.mode == SIM_REPLAY) {
                accumulator += frame_dt;
                while (accumulator >= FIXED_DT) {
                    sim_step(&world, &cmd, FIXED_DT);
                    if (world.last_sfx != SFX_NONE) {
                        ui_audio_play_sfx(world.last_sfx);
                    }
                    cmd.action_interact = false;
                    cmd.action_ability  = false;
                    cmd.action_decoy    = false;
                    accumulator -= FIXED_DT;
                }
            }
        }

        ui_render(&world);
    }

    ui_audio_shutdown();
    CloseWindow();
    return 0;
}