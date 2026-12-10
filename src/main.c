#include "core/simulation.h"
#include "ui/audio.h"
#include "ui/input.h"
#include "ui/render.h"
#include <raylib.h>

#define TARGET_FPS 60

int main(void) {
    const int screen_width  = 28 * (int)TILE_SIZE + 390;
    const int screen_height = 18 * (int)TILE_SIZE + 62;

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(screen_width, screen_height, "HEIST");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetWindowMinSize(960, 560);
    SetTargetFPS(TARGET_FPS);

    ui_audio_init();

    WorldState world;
    const uint32_t default_seed = 1337u;
    sim_init_level_one(&world, default_seed);
    sim_open_menu(&world);

    float accumulator = 0.0f;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11)) {
            ToggleFullscreen();
        }

        float frame_dt = GetFrameTime();
        if (frame_dt > 0.25f) frame_dt = 0.25f;

        ui_audio_update(&world, frame_dt);

        if (world.mode == SIM_MENU) {
            if (IsKeyPressed(KEY_ZERO)) {
                sim_select_level(&world, 0);
            } else if (IsKeyPressed(KEY_ONE)) {
                sim_select_level(&world, 1);
            } else if (IsKeyPressed(KEY_TWO)) {
                sim_select_level(&world, 2);
            } else if (IsKeyPressed(KEY_THREE)) {
                sim_select_level(&world, 3);
            } else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
                sim_select_level(&world, (world.selected_level + 3) % 4);
            } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
                sim_select_level(&world, (world.selected_level + 1) % 4);
            } else if (IsKeyPressed(KEY_T)) {
                sim_open_tutorial(&world);
            } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                sim_start_loading(&world, world.selected_level);
                ui_audio_play_sfx(SFX_DOOR);
                accumulator = 0.0f;
            }
        } else if (world.mode == SIM_TUTORIAL) {
            if (IsKeyPressed(KEY_ONE)) {
                world.tutorial_agent_idx = 0;
            } else if (IsKeyPressed(KEY_TWO)) {
                world.tutorial_agent_idx = 1;
            } else if (IsKeyPressed(KEY_THREE)) {
                world.tutorial_agent_idx = 2;
            } else if (IsKeyPressed(KEY_FOUR)) {
                world.tutorial_agent_idx = 3;
            } else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
                world.tutorial_agent_idx = (uint8_t)((world.tutorial_agent_idx + 3u) % 4u);
            } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
                world.tutorial_agent_idx = (uint8_t)((world.tutorial_agent_idx + 1u) % 4u);
            } else if (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_Q)) {
                sim_cycle_agent_skin(&world, world.tutorial_agent_idx);
                ui_audio_play_sfx(SFX_LOOT);
            } else if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_M) || IsKeyPressed(KEY_ENTER)) {
                sim_open_menu(&world);
            }
        } else if (world.mode == SIM_LOADING) {
            sim_step(&world, &(InputCommand){0}, frame_dt);
            accumulator = 0.0f;
        } else {
            if (IsKeyPressed(KEY_M)) {
                sim_open_menu(&world);
                accumulator = 0.0f;
            } else if (ui_wants_restart()) {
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
            } else if (world.mode == SIM_RUNNING || world.mode == SIM_PAUSED || world.mode == SIM_REPLAY) {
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
                        cmd.toggle_follow   = false;
                        accumulator -= FIXED_DT;
                    }
                }
            }
        }

        ui_render(&world);
    }

    ui_unload_textures();
    ui_audio_shutdown();
    CloseWindow();
    return 0;
}