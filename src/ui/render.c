#include "ui/render.h"
#include <math.h>
#include <raylib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static Color color_with_alpha(Color c, unsigned char a) {
    c.a = a;
    return c;
}

/* Lanza un rayo en el mapa hasta chocar con una celda que bloquee visión o alcanzar max_dist */
static Vector2 cast_vision_ray(const TileMap *map, Vec2 origin, float angle, float max_dist) {
    const float step = 4.0f;
    float cos_a = cosf(angle);
    float sin_a = sinf(angle);

    float dist = 0.0f;
    while (dist < max_dist) {
        dist += step;
        if (dist > max_dist) dist = max_dist;
        float px = origin.x + cos_a * dist;
        float py = origin.y + sin_a * dist;
        int gx = (int)floorf(px / TILE_SIZE);
        int gy = (int)floorf(py / TILE_SIZE);
        if (map_blocks_sight(map, gx, gy)) {
            return (Vector2){px, py};
        }
    }
    return (Vector2){origin.x + cos_a * max_dist, origin.y + sin_a * max_dist};
}

static void draw_map(const TileMap *map, uint32_t tick) {
    float pulse = 0.5f + 0.5f * sinf((float)tick * 0.08f);

    /* 1. Piso y sombras proyectadas por muros */
    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            int px = x * (int)TILE_SIZE;
            int py = y * (int)TILE_SIZE;
            int sz = (int)TILE_SIZE;
            TileType t = map->tiles[y][x];

            if (t == TILE_FLOOR || t == TILE_DOOR_OPEN || t == TILE_DOOR_CLOSED) {
                Color base = ((x + y) % 2 == 0) ? (Color){26, 30, 38, 255} : (Color){29, 34, 43, 255};
                DrawRectangle(px, py, sz, sz, base);
                DrawRectangleLines(px, py, sz, sz, (Color){35, 41, 51, 255});

                if (y > 0 && map->tiles[y - 1][x] == TILE_WALL) {
                    DrawRectangle(px, py, sz, 6, (Color){10, 12, 16, 130});
                }
                if (x > 0 && map->tiles[y][x - 1] == TILE_WALL) {
                    DrawRectangle(px, py, 5, sz, (Color){10, 12, 16, 100});
                }
            } else if (t == TILE_EXTRACTION) {
                unsigned char glow = (unsigned char)(140 + (int)(90.0f * pulse));
                DrawRectangle(px, py, sz, sz, (Color){20, 75, 48, 255});
                DrawRectangleLinesEx((Rectangle){(float)px + 2, (float)py + 2, (float)sz - 4, (float)sz - 4},
                                     2.0f, (Color){70, 235, 145, glow});
                DrawText("EXIT", px + 5, py + 11, 10, (Color){140, 255, 185, glow});
            }
        }
    }

    /* 2. Muros continuos con bisel y puertas orientadas según muros vecinos */
    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            int px = x * (int)TILE_SIZE;
            int py = y * (int)TILE_SIZE;
            int sz = (int)TILE_SIZE;
            TileType t = map->tiles[y][x];

            if (t == TILE_WALL) {
                bool wall_up    = (y > 0 && map->tiles[y - 1][x] == TILE_WALL);
                bool wall_down  = (y + 1 < map->height && map->tiles[y + 1][x] == TILE_WALL);
                bool wall_left  = (x > 0 && map->tiles[y][x - 1] == TILE_WALL);
                bool wall_right = (x + 1 < map->width && map->tiles[y][x + 1] == TILE_WALL);

                DrawRectangle(px, py, sz, sz, (Color){36, 43, 56, 255});
                if (!wall_up)    DrawRectangle(px, py, sz, 3, (Color){84, 98, 122, 255});
                if (!wall_down)  DrawRectangle(px, py + sz - 4, sz, 4, (Color){16, 20, 27, 255});
                if (!wall_left)  DrawRectangle(px, py, 2, sz, (Color){66, 78, 98, 255});
                if (!wall_right) DrawRectangle(px + sz - 2, py, 2, sz, (Color){20, 24, 32, 255});
            } else if (t == TILE_DOOR_CLOSED || t == TILE_DOOR_OPEN) {
                bool vertical = (y > 0 && map->tiles[y - 1][x] == TILE_WALL) ||
                                (y + 1 < map->height && map->tiles[y + 1][x] == TILE_WALL);
                bool closed = (t == TILE_DOOR_CLOSED);

                if (vertical) {
                    /* Marcos arriba y abajo */
                    DrawRectangle(px + 10, py, 12, 4, (Color){95, 105, 120, 255});
                    DrawRectangle(px + 10, py + sz - 4, 12, 4, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 12, py + 4, 8, sz - 8, (Color){205, 120, 42, 255});
                        DrawRectangleLines(px + 12, py + 4, 8, sz - 8, (Color){250, 180, 90, 255});
                        DrawCircle(px + sz / 2, py + sz / 2, 2.2f, (Color){255, 75, 75, 255});
                    } else {
                        /* Hoja abierta pivotada hacia un costado */
                        DrawRectangle(px + 12, py + 3, 14, 5, (Color){155, 95, 42, 210});
                        DrawCircle(px + 16, py + 5, 2.0f, (Color){80, 235, 135, 230});
                    }
                } else {
                    /* Marcos izquierda y derecha */
                    DrawRectangle(px, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    DrawRectangle(px + sz - 4, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 4, py + 12, sz - 8, 8, (Color){205, 120, 42, 255});
                        DrawRectangleLines(px + 4, py + 12, sz - 8, 8, (Color){250, 180, 90, 255});
                        DrawCircle(px + sz / 2, py + sz / 2, 2.2f, (Color){255, 75, 75, 255});
                    } else {
                        DrawRectangle(px + 3, py + 12, 5, 14, (Color){155, 95, 42, 210});
                        DrawCircle(px + 5, py + 16, 2.0f, (Color){80, 235, 135, 230});
                    }
                }
            }
        }
    }
}

static void draw_guard_vision_cone(const TileMap *map, const Guard *g, Color cone_color) {
    const int ray_count = 44;
    Vector2 origin = {g->pos.x, g->pos.y};
    float start_angle = g->facing_angle - g->vision_fov * 0.5f;
    float step_angle  = g->vision_fov / (float)ray_count;

    Vector2 prev_pt = cast_vision_ray(map, g->pos, start_angle, g->vision_range);
    Color edge_col  = color_with_alpha(cone_color, (unsigned char)(cone_color.a + 35));

    for (int i = 1; i <= ray_count; ++i) {
        float a = start_angle + step_angle * (float)i;
        Vector2 cur_pt = cast_vision_ray(map, g->pos, a, g->vision_range);

        DrawTriangle(origin, cur_pt, prev_pt, cone_color);
        DrawLineV(prev_pt, cur_pt, edge_col);
        prev_pt = cur_pt;
    }

    DrawLineV(origin, cast_vision_ray(map, g->pos, start_angle, g->vision_range), edge_col);
    DrawLineV(origin, prev_pt, edge_col);
}

static void draw_guards(const WorldState *world) {
    for (int i = 0; i < world->guard_count; ++i) {
        const Guard *g = &world->guards[i];

        Color cone_color = (Color){70, 175, 255, 42};
        Color body_color = (Color){45, 115, 210, 255};
        Color trim_color = (Color){150, 210, 255, 255};

        if (g->state == GUARD_SUSPICIOUS) {
            cone_color = (Color){245, 195, 50, 62};
            body_color = (Color){220, 155, 30, 255};
            trim_color = (Color){255, 230, 130, 255};
        } else if (g->state == GUARD_ALERT) {
            cone_color = (Color){245, 55, 55, 78};
            body_color = (Color){215, 38, 38, 255};
            trim_color = (Color){255, 150, 150, 255};
        }

        draw_guard_vision_cone(&world->map, g, cone_color);

        DrawCircle((int)g->pos.x + 2, (int)g->pos.y + 3, g->radius, (Color){8, 10, 14, 150});

        Vector2 center = {g->pos.x, g->pos.y};
        Vector2 nose = {
            g->pos.x + cosf(g->facing_angle) * (g->radius + 5.0f),
            g->pos.y + sinf(g->facing_angle) * (g->radius + 5.0f)
        };
        DrawLineEx(center, nose, 4.0f, trim_color);
        DrawCircleV(center, g->radius, body_color);
        DrawCircleLines((int)g->pos.x, (int)g->pos.y, g->radius, trim_color);
        DrawCircleV(center, 4.0f, (Color){20, 26, 36, 255});

        if (g->alert_meter > 0.02f) {
            int bar_w = 26;
            int bx = (int)g->pos.x - bar_w / 2;
            int by = (int)(g->pos.y - g->radius - 12.0f);
            DrawRectangle(bx - 1, by - 1, bar_w + 2, 6, (Color){10, 12, 16, 220});
            DrawRectangle(bx, by, (int)((float)bar_w * g->alert_meter), 4, trim_color);

            const char *badge = (g->state == GUARD_ALERT) ? "!" : "?";
            DrawText(badge, (int)g->pos.x - 3, by - 14, 14, trim_color);
        }
    }
}

static void draw_terminals_and_agents(const WorldState *world) {
    float pulse = 0.5f + 0.5f * sinf((float)world->tick * 0.12f);

    for (int i = 0; i < world->terminal_count; ++i) {
        const Terminal *t = &world->terminals[i];
        int rx = (int)(t->pos.x - t->radius);
        int ry = (int)(t->pos.y - t->radius);
        int rw = (int)(t->radius * 2.0f);

        Color frame_col = t->hacked ? (Color){60, 230, 135, 255} : (Color){55, 195, 245, 255};
        Color core_col  = t->hacked ? (Color){22, 85, 52, 255}  : (Color){20, 62, 88, 255};

        DrawRectangle(rx + 2, ry + 3, rw, rw, (Color){8, 10, 14, 150});
        DrawRectangle(rx, ry, rw, rw, core_col);
        DrawRectangleLinesEx((Rectangle){(float)rx, (float)ry, (float)rw, (float)rw}, 2.0f, frame_col);

        DrawRectangle(rx + 5, ry + 6, rw - 10, 3, frame_col);
        DrawRectangle(rx + 5, ry + 12, rw - 14, 3, frame_col);
        DrawCircle(rx + rw - 6, ry + rw - 6, 2.5f, t->hacked ? GREEN : SKYBLUE);

        if (!t->hacked && t->hack_progress > 0.0f) {
            for (int a = 0; a < world->agent_count; ++a) {
                if (world->agents[a].extracted) continue;
                float dx = world->agents[a].pos.x - t->pos.x;
                float dy = world->agents[a].pos.y - t->pos.y;
                float reach = world->agents[a].radius + t->radius + 10.0f;
                if (dx * dx + dy * dy <= reach * reach) {
                    DrawLineEx((Vector2){world->agents[a].pos.x, world->agents[a].pos.y},
                               (Vector2){t->pos.x, t->pos.y}, 2.0f, (Color){120, 235, 255, 180});
                }
            }

            int bar_w = 38;
            int bx = (int)t->pos.x - bar_w / 2;
            int by = (int)(t->pos.y - t->radius - 11.0f);
            DrawRectangle(bx - 1, by - 1, bar_w + 2, 7, (Color){10, 12, 16, 230});
            DrawRectangle(bx, by, (int)((float)bar_w * t->hack_progress), 5, (Color){70, 235, 150, 255});
        }
    }

    for (int i = 0; i < world->agent_count; ++i) {
        const Agent *a = &world->agents[i];
        if (a->extracted) continue;

        bool is_active = (i == (int)world->active_agent_idx);
        Color main_col = (a->role == ROLE_INFILTRATOR)
                             ? (Color){65, 210, 125, 255}
                             : (Color){175, 95, 245, 255};
        Color ring_col = (a->role == ROLE_INFILTRATOR)
                             ? (Color){170, 255, 200, 255}
                             : (Color){225, 180, 255, 255};

        if (is_active) {
            float halo_r = a->radius + 4.5f + 2.0f * pulse;
            DrawCircleLines((int)a->pos.x, (int)a->pos.y, halo_r, (Color){255, 225, 85, 230});
            DrawCircle((int)a->pos.x, (int)a->pos.y, halo_r, (Color){255, 225, 85, 28});
        }

        DrawCircle((int)a->pos.x + 2, (int)a->pos.y + 3, a->radius, (Color){8, 10, 14, 150});
        DrawCircleV((Vector2){a->pos.x, a->pos.y}, a->radius, main_col);
        DrawCircleLines((int)a->pos.x, (int)a->pos.y, a->radius, ring_col);

        if (a->role == ROLE_INFILTRATOR) {
            DrawCircle((int)a->pos.x, (int)a->pos.y, 4.0f, (Color){20, 45, 32, 255});
        } else {
            DrawPoly((Vector2){a->pos.x, a->pos.y}, 4, 6.0f, 0.0f, (Color){42, 20, 65, 255});
        }
    }
}

static void draw_hud(const WorldState *world, int virtual_w, int virtual_h) {
    const int hud_y = world->map.height * (int)TILE_SIZE;
    const int hud_h = virtual_h - hud_y;

    DrawRectangle(0, hud_y, virtual_w, hud_h, (Color){14, 17, 23, 255});
    DrawLine(0, hud_y, virtual_w, hud_y, (Color){58, 68, 86, 255});

    for (int i = 0; i < world->agent_count; ++i) {
        int card_x = 12 + i * 195;
        int card_y = hud_y + 8;
        int card_w = 186;
        int card_h = 30;

        bool active = (i == (int)world->active_agent_idx);
        Color border = active ? (Color){255, 220, 80, 255} : (Color){48, 56, 70, 255};
        Color bg     = active ? (Color){28, 34, 46, 255}   : (Color){20, 24, 32, 255};

        DrawRectangle(card_x, card_y, card_w, card_h, bg);
        DrawRectangleLines(card_x, card_y, card_w, card_h, border);

        Color dot_col = (i == 0) ? (Color){65, 210, 125, 255} : (Color){175, 95, 245, 255};
        DrawCircle(card_x + 14, card_y + 15, 6.0f, dot_col);

        const char *name = (i == 0) ? "1: INFILTRATOR" : "2: HACKER";
        const char *stat = world->agents[i].extracted ? "EXTRAIDO" : (active ? "ACTIVO" : "ESPERA");
        Color stat_col   = world->agents[i].extracted ? GREEN : (active ? YELLOW : GRAY);

        DrawText(name, card_x + 26, card_y + 5, 11, RAYWHITE);
        DrawText(stat, card_x + 26, card_y + 17, 10, stat_col);
    }

    DrawText("[TAB/1/2] Agente  [WASD] Mover  [E] Puerta  [SPACE] Pausa  [P] Replay  [R] Reiniciar",
             14, hud_y + 46, 13, (Color){165, 175, 195, 255});

    DrawText(TextFormat("TICK %05u", world->tick), virtual_w - 115, hud_y + 10, 14, (Color){130, 145, 170, 255});

    if (world->mode == SIM_PAUSED) {
        DrawRectangle(virtual_w - 175, hud_y + 28, 162, 24, (Color){65, 52, 15, 255});
        DrawRectangleLines(virtual_w - 175, hud_y + 28, 162, 24, YELLOW);
        DrawText("PAUSA TACTICA", virtual_w - 163, hud_y + 34, 14, YELLOW);
    } else if (world->mode == SIM_REPLAY) {
        DrawRectangle(virtual_w - 185, hud_y + 28, 172, 24, (Color){18, 48, 72, 255});
        DrawRectangleLines(virtual_w - 185, hud_y + 28, 172, 24, SKYBLUE);
        DrawText(TextFormat("REPLAY %u/%u", world->replay.playback_cursor, world->replay.total_ticks),
                 virtual_w - 175, hud_y + 34, 13, SKYBLUE);
    } else if (world->mode == SIM_VICTORY) {
        DrawRectangle(0, 0, virtual_w, hud_y, (Color){10, 34, 24, 195});
        DrawText("MISION COMPLETADA", virtual_w / 2 - 145, hud_y / 2 - 24, 28, (Color){80, 245, 155, 255});
        DrawText("Presiona [P] para ver el Replay determinista o [R] para reintentar",
                 virtual_w / 2 - 225, hud_y / 2 + 12, 15, RAYWHITE);
    } else if (world->mode == SIM_DEFEAT) {
        DrawRectangle(0, 0, virtual_w, hud_y, (Color){44, 12, 14, 195});
        DrawText("AGENTE CAPTURADO", virtual_w / 2 - 135, hud_y / 2 - 24, 28, (Color){255, 85, 85, 255});
        DrawText("Presiona [P] para analizar el Replay o [R] para reiniciar",
                 virtual_w / 2 - 205, hud_y / 2 + 12, 15, RAYWHITE);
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
    ClearBackground((Color){10, 12, 16, 255});
    BeginMode2D(cam);

    draw_map(&world->map, world->tick);
    draw_guards(world);
    draw_terminals_and_agents(world);
    draw_hud(world, virtual_w, virtual_h);

    EndMode2D();
    EndDrawing();
}