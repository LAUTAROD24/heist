#include "ui/render.h"
#include <math.h>
#include <raylib.h>

#ifndef RAD2DEG
#define RAD2DEG (180.0f / 3.14159265358979323846f)
#endif

static void draw_map(const TileMap *map) {
    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            int px = x * (int)TILE_SIZE;
            int py = y * (int)TILE_SIZE;
            int sz = (int)TILE_SIZE;

            switch (map->tiles[y][x]) {
                case TILE_FLOOR:
                    DrawRectangle(px, py, sz, sz, (Color){34, 38, 46, 255});
                    DrawRectangleLines(px, py, sz, sz, (Color){44, 49, 58, 255});
                    break;
                case TILE_WALL:
                    DrawRectangle(px, py, sz, sz, (Color){18, 20, 26, 255});
                    DrawRectangleLines(px, py, sz, sz, (Color){62, 68, 82, 255});
                    break;
                case TILE_DOOR_CLOSED:
                    DrawRectangle(px, py, sz, sz, (Color){34, 38, 46, 255});
                    DrawRectangle(px + 4, py + 4, sz - 8, sz - 8, (Color){180, 110, 40, 255});
                    break;
                case TILE_DOOR_OPEN:
                    DrawRectangle(px, py, sz, sz, (Color){48, 56, 66, 255});
                    DrawRectangleLines(px + 2, py + 2, sz - 4, sz - 4, (Color){180, 110, 40, 140});
                    break;
                case TILE_EXTRACTION:
                    DrawRectangle(px, py, sz, sz, (Color){30, 110, 65, 255});
                    DrawRectangleLines(px + 2, py + 2, sz - 4, sz - 4, (Color){90, 230, 140, 255});
                    break;
            }
        }
    }
}

static void draw_guards(const WorldState *world) {
    for (int i = 0; i < world->guard_count; ++i) {
        const Guard *g = &world->guards[i];

        Color cone_color = (Color){80, 180, 255, 45};
        Color body_color = (Color){60, 130, 220, 255};
        if (g->state == GUARD_SUSPICIOUS) {
            cone_color = (Color){245, 200, 60, 65};
            body_color = (Color){235, 175, 40, 255};
        } else if (g->state == GUARD_ALERT) {
            cone_color = (Color){240, 60, 60, 80};
            body_color = (Color){225, 45, 45, 255};
        }

        float start_deg = (g->facing_angle - g->vision_fov * 0.5f) * RAD2DEG;
        float end_deg   = (g->facing_angle + g->vision_fov * 0.5f) * RAD2DEG;
        DrawCircleSector((Vector2){g->pos.x, g->pos.y}, g->vision_range, start_deg, end_deg, 24, cone_color);

        DrawCircleV((Vector2){g->pos.x, g->pos.y}, g->radius, body_color);
        DrawCircleLines((int)g->pos.x, (int)g->pos.y, g->radius, WHITE);
    }
}

static void draw_terminals_and_agents(const WorldState *world) {
    for (int i = 0; i < world->terminal_count; ++i) {
        const Terminal *t = &world->terminals[i];
        Color col = t->hacked ? (Color){70, 220, 130, 255} : (Color){65, 195, 235, 255};
        DrawRectangle((int)(t->pos.x - t->radius), (int)(t->pos.y - t->radius),
                      (int)(t->radius * 2.0f), (int)(t->radius * 2.0f), col);

        if (!t->hacked && t->hack_progress > 0.0f) {
            int bar_w = 34;
            int bx = (int)t->pos.x - bar_w / 2;
            int by = (int)(t->pos.y - t->radius - 10.0f);
            DrawRectangle(bx, by, bar_w, 5, DARKGRAY);
            DrawRectangle(bx, by, (int)((float)bar_w * t->hack_progress), 5, GREEN);
        }
    }

    for (int i = 0; i < world->agent_count; ++i) {
        const Agent *a = &world->agents[i];
        if (a->extracted) continue;

        Color col = (a->role == ROLE_INFILTRATOR)
                        ? (Color){90, 215, 135, 255}
                        : (Color){185, 115, 245, 255};
        DrawCircleV((Vector2){a->pos.x, a->pos.y}, a->radius, col);

        if (i == (int)world->active_agent_idx) {
            DrawCircleLines((int)a->pos.x, (int)a->pos.y, a->radius + 4.0f, YELLOW);
        }
    }
}

static void draw_hud(const WorldState *world, int virtual_w, int virtual_h) {
    const int hud_y = world->map.height * (int)TILE_SIZE;
    DrawRectangle(0, hud_y, virtual_w, virtual_h - hud_y, (Color){16, 18, 24, 255});

    const char *agent_label = (world->active_agent_idx == 0) ? "INFILTRATOR (Rapido)" : "HACKER (Hackeo x1.5)";
    DrawText(TextFormat("Agente [TAB]: %s | Tick: %u", agent_label, world->tick), 16, hud_y + 12, 18, RAYWHITE);
    DrawText("[WASD] Mover | [E] Puerta | [SPACE] Pausa | [P] Replay | [R] Reiniciar", 16, hud_y + 38, 16, LIGHTGRAY);

    if (world->mode == SIM_PAUSED) {
        DrawText("PAUSA TACTICA", virtual_w - 180, hud_y + 22, 20, YELLOW);
    } else if (world->mode == SIM_REPLAY) {
        DrawText(TextFormat("REPLAY %u/%u", world->replay.playback_cursor, world->replay.total_ticks),
                 virtual_w - 200, hud_y + 22, 20, SKYBLUE);
    } else if (world->mode == SIM_VICTORY) {
        DrawRectangle(0, 0, virtual_w, hud_y, (Color){10, 40, 25, 175});
        DrawText("MISION COMPLETADA - [P] Ver Replay | [R] Reiniciar", 130, hud_y / 2 - 12, 22, GREEN);
    } else if (world->mode == SIM_DEFEAT) {
        DrawRectangle(0, 0, virtual_w, hud_y, (Color){50, 10, 10, 175});
        DrawText("AGENTE CAPTURADO - [P] Ver Replay | [R] Reiniciar", 145, hud_y / 2 - 12, 22, RED);
    }
}

void ui_render(const WorldState *world) {
    const int virtual_w = world->map.width * (int)TILE_SIZE;
    const int virtual_h = world->map.height * (int)TILE_SIZE + 68;

    float scale_x = (float)GetScreenWidth() / (float)virtual_w;
    float scale_y = (float)GetScreenHeight() / (float)virtual_h;
    float scale   = (scale_x < scale_y) ? scale_x : scale_y;

    Camera2D cam = {0};
    cam.target   = (Vector2){0.0f, 0.0f};
    cam.offset   = (Vector2){
        ((float)GetScreenWidth()  - (float)virtual_w * scale) * 0.5f,
        ((float)GetScreenHeight() - (float)virtual_h * scale) * 0.5f
    };
    cam.rotation = 0.0f;
    cam.zoom     = scale;

    BeginDrawing();
    ClearBackground((Color){12, 14, 18, 255});
    BeginMode2D(cam);

    draw_map(&world->map);
    draw_guards(world);
    draw_terminals_and_agents(world);
    draw_hud(world, virtual_w, virtual_h);

    EndMode2D();
    EndDrawing();
}