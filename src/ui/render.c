#include "ui/render.h"
#include <math.h>
#include <raylib.h>

static Color color_with_alpha(Color c, unsigned char a) {
    c.a = a;
    return c;
}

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

static void draw_vision_cone(const TileMap *map, Vec2 pos, float facing, float fov, float range, Color cone_color) {
    const int ray_count = 40;
    Vector2 origin = {pos.x, pos.y};
    float start_angle = facing - fov * 0.5f;
    float step_angle  = fov / (float)ray_count;

    Vector2 prev_pt = cast_vision_ray(map, pos, start_angle, range);
    Color edge_col  = color_with_alpha(cone_color, (unsigned char)(cone_color.a + 32));

    for (int i = 1; i <= ray_count; ++i) {
        float a = start_angle + step_angle * (float)i;
        Vector2 cur_pt = cast_vision_ray(map, pos, a, range);
        DrawTriangle(origin, cur_pt, prev_pt, cone_color);
        DrawLineV(prev_pt, cur_pt, edge_col);
        prev_pt = cur_pt;
    }
}

static void draw_map(const WorldState *world) {
    const TileMap *map = &world->map;
    float pulse = 0.5f + 0.5f * sinf((float)world->tick * 0.08f);

    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            int px = x * (int)TILE_SIZE;
            int py = y * (int)TILE_SIZE;
            int sz = (int)TILE_SIZE;
            TileType t = map->tiles[y][x];

            if (t == TILE_EXTRACTION) {
                unsigned char glow = (unsigned char)(140 + (int)(90.0f * pulse));
                DrawRectangle(px, py, sz, sz, (Color){20, 75, 48, 255});
                DrawRectangleLinesEx((Rectangle){(float)px + 2, (float)py + 2, (float)sz - 4, (float)sz - 4},
                                     2.0f, (Color){70, 235, 145, glow});
                DrawText("EXIT", px + 5, py + 11, 10, (Color){140, 255, 185, glow});
            } else if (t != TILE_WALL) {
                Color base = ((x + y) % 2 == 0) ? (Color){26, 30, 38, 255} : (Color){29, 34, 43, 255};
                DrawRectangle(px, py, sz, sz, base);
                DrawRectangleLines(px, py, sz, sz, (Color){35, 41, 51, 255});

                if (y > 0 && map->tiles[y - 1][x] == TILE_WALL) {
                    DrawRectangle(px, py, sz, 6, (Color){10, 12, 16, 130});
                }
                if (x > 0 && map->tiles[y][x - 1] == TILE_WALL) {
                    DrawRectangle(px, py, 5, sz, (Color){10, 12, 16, 100});
                }
            }
        }
    }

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
                    DrawRectangle(px + 10, py, 12, 4, (Color){95, 105, 120, 255});
                    DrawRectangle(px + 10, py + sz - 4, 12, 4, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 12, py + 4, 8, sz - 8, (Color){205, 120, 42, 255});
                        DrawRectangleLines(px + 12, py + 4, 8, sz - 8, (Color){250, 180, 90, 255});
                    } else {
                        DrawRectangle(px + 12, py + 3, 14, 5, (Color){155, 95, 42, 210});
                    }
                } else {
                    DrawRectangle(px, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    DrawRectangle(px + sz - 4, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 4, py + 12, sz - 8, 8, (Color){205, 120, 42, 255});
                        DrawRectangleLines(px + 4, py + 12, sz - 8, 8, (Color){250, 180, 90, 255});
                    } else {
                        DrawRectangle(px + 3, py + 12, 5, 14, (Color){155, 95, 42, 210});
                    }
                }
            } else if (t == TILE_VAULT_DOOR) {
                /* Compuerta blindada de boveda */
                DrawRectangle(px + 4, py + 2, sz - 8, sz - 4, (Color){70, 78, 92, 255});
                DrawRectangleLinesEx((Rectangle){(float)px + 4, (float)py + 2, (float)sz - 8, (float)sz - 4},
                                     2.0f, (Color){220, 185, 75, 255});
                DrawCircle(px + sz / 2, py + sz / 2, 6.0f, (Color){40, 46, 56, 255});
                DrawCircleLines(px + sz / 2, py + sz / 2, 6.0f, GOLD);

                if (world->vault_drill > 0.0f && !world->vault_opened) {
                    DrawRectangle(px - 4, py - 9, 40, 6, BLACK);
                    DrawRectangle(px - 3, py - 8, (int)(38.0f * world->vault_drill), 4, ORANGE);
                }
            }
        }
    }
}

static void draw_security(const WorldState *world) {
    /* Camaras de seguridad */
    for (int c = 0; c < world->camera_count; ++c) {
        const SecurityCamera *cam = &world->cameras[c];
        if (cam->disabled_timer <= 0.0f) {
            Color c_col = cam->alerting ? (Color){255, 50, 50, 75} : (Color){180, 120, 255, 34};
            draw_vision_cone(&world->map, cam->pos, cam->current_angle, cam->vision_fov, cam->vision_range, c_col);
        }
        Color body = (cam->disabled_timer > 0.0f) ? DARKGRAY : (cam->alerting ? RED : VIOLET);
        DrawCircleV((Vector2){cam->pos.x, cam->pos.y}, 6.0f, body);
        DrawCircleLines((int)cam->pos.x, (int)cam->pos.y, 6.0f, WHITE);
        if (cam->disabled_timer > 0.0f) {
            DrawText("EMP", (int)cam->pos.x - 10, (int)cam->pos.y - 16, 10, SKYBLUE);
        }
    }

    /* Guardias */
    for (int i = 0; i < world->guard_count; ++i) {
        const Guard *g = &world->guards[i];
        if (g->state == GUARD_UNCONSCIOUS) {
            DrawCircleV((Vector2){g->pos.x, g->pos.y}, g->radius, (Color){50, 65, 90, 180});
            DrawText("ZZZ", (int)g->pos.x - 10, (int)g->pos.y - 16, 10, LIGHTGRAY);
            continue;
        }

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

        draw_vision_cone(&world->map, g->pos, g->facing_angle, g->vision_fov, g->vision_range, cone_color);

        Vector2 center = {g->pos.x, g->pos.y};
        Vector2 nose = {
            g->pos.x + cosf(g->facing_angle) * (g->radius + 5.0f),
            g->pos.y + sinf(g->facing_angle) * (g->radius + 5.0f)
        };
        DrawLineEx(center, nose, 4.0f, trim_color);
        DrawCircleV(center, g->radius, body_color);
        DrawCircleLines((int)g->pos.x, (int)g->pos.y, g->radius, trim_color);
    }
}

static void draw_objectives_and_agents(const WorldState *world) {
    float pulse = 0.5f + 0.5f * sinf((float)world->tick * 0.12f);

    /* Terminales */
    for (int i = 0; i < world->terminal_count; ++i) {
        const Terminal *t = &world->terminals[i];
        int rx = (int)(t->pos.x - t->radius);
        int ry = (int)(t->pos.y - t->radius);
        int rw = (int)(t->radius * 2.0f);

        Color frame_col = t->hacked ? (Color){60, 230, 135, 255} : (Color){55, 195, 245, 255};
        DrawRectangle(rx, ry, rw, rw, (Color){20, 55, 78, 255});
        DrawRectangleLinesEx((Rectangle){(float)rx, (float)ry, (float)rw, (float)rw}, 2.0f, frame_col);
        DrawText("SRV", rx + 4, ry + 8, 9, frame_col);

        if (!t->hacked && t->hack_progress > 0.0f) {
            int bar_w = 36;
            DrawRectangle((int)t->pos.x - bar_w / 2, (int)(t->pos.y - t->radius - 10.0f),
                          (int)((float)bar_w * t->hack_progress), 5, GREEN);
        }
    }

    /* Lingotes y bolsas de botin en la boveda */
    for (int l = 0; l < world->loot_count; ++l) {
        if (world->loot[l].collected) continue;
        Vec2 p = world->loot[l].pos;
        DrawRectangle((int)p.x - 9, (int)p.y - 6, 18, 12, GOLD);
        DrawRectangleLines((int)p.x - 9, (int)p.y - 6, 18, 12, YELLOW);
        DrawText("$", (int)p.x - 3, (int)p.y - 5, 10, BLACK);
    }

    /* Agentes */
    for (int i = 0; i < world->agent_count; ++i) {
        const Agent *a = &world->agents[i];
        if (a->extracted) continue;

        bool is_active = (i == (int)world->active_agent_idx);
        Color main_col = (a->role == ROLE_INFILTRATOR) ? (Color){65, 210, 125, 255}
                       : (a->role == ROLE_HACKER)      ? (Color){175, 95, 245, 255}
                                                       : (Color){240, 140, 50, 255};

        if (is_active) {
            float halo_r = a->radius + 4.5f + 2.0f * pulse;
            DrawCircleLines((int)a->pos.x, (int)a->pos.y, halo_r, YELLOW);
        }

        DrawCircleV((Vector2){a->pos.x, a->pos.y}, a->radius, main_col);
        DrawCircleLines((int)a->pos.x, (int)a->pos.y, a->radius, WHITE);

        if (a->carrying_loot) {
            DrawCircle((int)a->pos.x + 8, (int)a->pos.y - 8, 4.0f, GOLD);
        }
    }
}

static void draw_hud(const WorldState *world, int virtual_w, int virtual_h) {
    const int hud_y = world->map.height * (int)TILE_SIZE;
    const int hud_h = virtual_h - hud_y;

    /* Barra superior de Radio / Comms cinematografica */
    DrawRectangle(0, 0, virtual_w, 26, (Color){12, 15, 22, 215});
    DrawText(world->radio_msg, 12, 6, 13, (world->heat == HEAT_LOCKDOWN) ? RED : SKYBLUE);

    if (world->heat == HEAT_LOCKDOWN) {
        DrawText(TextFormat("SWAT EN: %.1fs", world->swat_timer), virtual_w - 135, 5, 15, RED);
    } else {
        DrawText("ESTADO: SIGILO", virtual_w - 135, 6, 13, GREEN);
    }

    /* Panel inferior de Especialistas */
    DrawRectangle(0, hud_y, virtual_w, hud_h, (Color){14, 17, 23, 255});
    DrawLine(0, hud_y, virtual_w, hud_y, (Color){58, 68, 86, 255});

    const char *names[3]    = {"1: MASTERMIND", "2: HACKER", "3: BREACHER"};
    const char *skills[3]   = {"[Q] Takedown", "[Q] Pulso EMP", "[Q] Taladro"};
    Color dot_cols[3]       = {{65, 210, 125, 255}, {175, 95, 245, 255}, {240, 140, 50, 255}};

    for (int i = 0; i < world->agent_count; ++i) {
        int card_x = 12 + i * 210;
        int card_y = hud_y + 8;
        int card_w = 200;
        int card_h = 32;

        bool active = (i == (int)world->active_agent_idx);
        DrawRectangle(card_x, card_y, card_w, card_h, active ? (Color){28, 34, 46, 255} : (Color){20, 24, 32, 255});
        DrawRectangleLines(card_x, card_y, card_w, card_h, active ? YELLOW : (Color){48, 56, 70, 255});
        DrawCircle(card_x + 14, card_y + 16, 6.0f, dot_cols[i]);

        DrawText(names[i], card_x + 26, card_y + 4, 11, RAYWHITE);
        if (world->agents[i].extracted) {
            DrawText("EXTRAIDO", card_x + 26, card_y + 17, 10, GREEN);
        } else if (world->agents[i].ability_cooldown > 0.0f) {
            DrawText(TextFormat("CD: %.1fs", world->agents[i].ability_cooldown), card_x + 26, card_y + 17, 10, ORANGE);
        } else {
            DrawText(skills[i], card_x + 26, card_y + 17, 10, active ? YELLOW : GRAY);
        }
    }

    DrawText(TextFormat("BOTIN: $%d", world->total_cash), virtual_w - 185, hud_y + 14, 17, GOLD);
    DrawText("[1/2/3/TAB] Agente  [WASD] Mover  [E] Puerta/Botin  [Q] Habilidad  [SPACE] Pausa  [P] Replay  [R] Reiniciar",
             14, hud_y + 46, 12, (Color){165, 175, 195, 255});

    if (world->mode == SIM_VICTORY) {
        DrawRectangle(0, 0, virtual_w, hud_y, (Color){10, 34, 24, 200});
        DrawText(TextFormat("GOLPE COMPLETADO - BOTIN: $%d", world->total_cash), virtual_w / 2 - 220, hud_y / 2 - 24, 26, GREEN);
        DrawText("[P] Ver Replay Tactico | [R] Jugar de nuevo", virtual_w / 2 - 155, hud_y / 2 + 12, 15, RAYWHITE);
    } else if (world->mode == SIM_DEFEAT) {
        DrawRectangle(0, 0, virtual_w, hud_y, (Color){44, 12, 14, 200});
        DrawText("GOLPE FALLIDO - EQUIPO CAPTURADO", virtual_w / 2 - 220, hud_y / 2 - 24, 26, RED);
        DrawText("[P] Analizar Replay | [R] Reintentar golpe", virtual_w / 2 - 150, hud_y / 2 + 12, 15, RAYWHITE);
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

    draw_map(world);
    draw_security(world);
    draw_objectives_and_agents(world);
    draw_hud(world, virtual_w, virtual_h);

    EndMode2D();
    EndDrawing();
}