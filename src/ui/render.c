#include "ui/render.h"
#include <math.h>
#include <raylib.h>

#define PANEL_W 320
#define TOP_BAR_H 36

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
    const int ray_count = 44;
    Vector2 origin = {pos.x, pos.y};
    float start_angle = facing - fov * 0.5f;
    float step_angle  = fov / (float)ray_count;

    Vector2 prev_pt = cast_vision_ray(map, pos, start_angle, range);
    Color edge_col  = color_with_alpha(cone_color, (unsigned char)(cone_color.a + 40));

    for (int i = 1; i <= ray_count; ++i) {
        float a = start_angle + step_angle * (float)i;
        Vector2 cur_pt = cast_vision_ray(map, pos, a, range);
        DrawTriangle(origin, cur_pt, prev_pt, cone_color);
        DrawLineV(prev_pt, cur_pt, edge_col);
        prev_pt = cur_pt;
    }
}

/* Renderizado top-down realista: sombra de contacto, torso articulado, brazos animados, cabeza y equipo */
static void draw_humanoid_topdown(Vec2 pos, float angle, float walk_cycle,
                                  Color jacket_col, Color trim_col, Color head_col,
                                  int gear_type, bool is_selected, float pulse) {
    float c = cosf(angle);
    float s = sinf(angle);
    /* Vector perpendicular (derecha del personaje) */
    float rx = -s;
    float ry =  c;

    float swing = sinf(walk_cycle) * 3.8f;

    /* 0. Halo tactico si esta seleccionado */
    if (is_selected) {
        DrawCircleLines((int)pos.x, (int)pos.y, 16.5f + 2.0f * pulse, YELLOW);
    }

    /* 1. Sombra de contacto proyectada en el piso */
    DrawCircle((int)(pos.x + 2.5f), (int)(pos.y + 3.5f), 11.5f, (Color){6, 8, 12, 135});

    /* 2. Pies alternando paso */
    Vector2 foot_l = {pos.x - rx * 4.5f + c * swing, pos.y - ry * 4.5f + s * swing};
    Vector2 foot_r = {pos.x + rx * 4.5f - c * swing, pos.y + ry * 4.5f - s * swing};
    DrawCircleV(foot_l, 3.2f, (Color){18, 20, 26, 255});
    DrawCircleV(foot_r, 3.2f, (Color){18, 20, 26, 255});

    /* 3. Brazos y manos adelantadas */
    Vector2 shoulder_l = {pos.x - rx * 8.5f, pos.y - ry * 8.5f};
    Vector2 shoulder_r = {pos.x + rx * 8.5f, pos.y + ry * 8.5f};
    Vector2 hand_l     = {shoulder_l.x + c * (6.5f - swing * 0.5f), shoulder_l.y + s * (6.5f - swing * 0.5f)};
    Vector2 hand_r     = {shoulder_r.x + c * (6.5f + swing * 0.5f), shoulder_r.y + s * (6.5f + swing * 0.5f)};

    DrawLineEx(shoulder_l, hand_l, 4.2f, jacket_col);
    DrawLineEx(shoulder_r, hand_r, 4.2f, jacket_col);
    DrawCircleV(hand_l, 2.5f, (Color){215, 175, 145, 255});
    DrawCircleV(hand_r, 2.5f, (Color){215, 175, 145, 255});

    /* 4. Equipamiento especifico segun rol */
    if (gear_type == 1) {
        /* Mastermind: Cuchillo tactico / silenciador en mano derecha */
        Vector2 tip = {hand_r.x + c * 5.5f, hand_r.y + s * 5.5f};
        DrawLineEx(hand_r, tip, 2.0f, LIGHTGRAY);
    } else if (gear_type == 2) {
        /* Hacker: Mochila servidor + visera holografica */
        Vector2 pack = {pos.x - c * 6.5f, pos.y - s * 6.5f};
        DrawCircleV(pack, 5.2f, (Color){32, 38, 54, 255});
        DrawCircleLines((int)pack.x, (int)pack.y, 5.2f, SKYBLUE);
    } else if (gear_type == 3) {
        /* Breacher: Taladro termico pesado sostenido al frente */
        Vector2 drill_base = {pos.x + c * 7.0f, pos.y + s * 7.0f};
        Vector2 drill_tip  = {pos.x + c * 15.0f, pos.y + s * 15.0f};
        DrawLineEx(drill_base, drill_tip, 4.5f, DARKGRAY);
        DrawCircleV(drill_tip, 2.2f, ORANGE);
    } else if (gear_type == 4 || gear_type == 5) {
        /* Guardia / Blindado: Linterna tactica en hombro derecho */
        Vector2 lamp = {shoulder_r.x + c * 4.0f, shoulder_r.y + s * 4.0f};
        DrawCircleV(lamp, 2.2f, (Color){255, 245, 190, 255});
    }

    /* 5. Torso / Hombros (capsula ancha orientada) */
    DrawLineEx(shoulder_l, shoulder_r, 9.5f, jacket_col);
    DrawCircleV(shoulder_l, 4.6f, trim_col);
    DrawCircleV(shoulder_r, 4.6f, trim_col);

    /* Chaleco antibalas / detalles del pecho */
    Vector2 chest = {pos.x + c * 1.5f, pos.y + s * 1.5f};
    DrawCircleV(chest, 6.2f, trim_col);

    /* 6. Cabeza + visor / gorra */
    Vector2 head = {pos.x + c * 2.2f, pos.y + s * 2.2f};
    DrawCircleV(head, 5.4f, head_col);
    DrawCircleLines((int)head.x, (int)head.y, 5.4f, (Color){18, 22, 30, 220});

    /* Visor frontal para dar lectura instantanea de hacia donde mira */
    Vector2 visor_l = {head.x + c * 3.5f - rx * 3.0f, head.y + s * 3.5f - ry * 3.0f};
    Vector2 visor_r = {head.x + c * 3.5f + rx * 3.0f, head.y + s * 3.5f + ry * 3.0f};
    Color visor_col = (gear_type == 2) ? SKYBLUE : (gear_type == 5 ? GOLD : (Color){230, 240, 255, 220});
    DrawLineEx(visor_l, visor_r, 2.2f, visor_col);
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
                unsigned char glow = (unsigned char)(140 + (int)(95.0f * pulse));
                DrawRectangle(px, py, sz, sz, (Color){18, 68, 44, 255});
                DrawRectangleLinesEx((Rectangle){(float)px + 2, (float)py + 2, (float)sz - 4, (float)sz - 4},
                                     2.0f, (Color){70, 240, 150, glow});
                DrawText("SALIDA", px + 2, py + 11, 8, (Color){160, 255, 200, glow});
            } else if (t != TILE_WALL) {
                Color base = (world->level_id == 2)
                                 ? (((x + y) % 2 == 0) ? (Color){24, 25, 34, 255} : (Color){28, 29, 40, 255})
                                 : (((x + y) % 2 == 0) ? (Color){22, 27, 35, 255} : (Color){25, 30, 39, 255});
                DrawRectangle(px, py, sz, sz, base);
                DrawRectangleLines(px, py, sz, sz, (Color){32, 37, 48, 255});

                /* Sombra ambiental proyectada por muros superiores e izquierdos */
                if (y > 0 && map->tiles[y - 1][x] == TILE_WALL) {
                    DrawRectangle(px, py, sz, 8, (Color){8, 10, 14, 150});
                }
                if (x > 0 && map->tiles[y][x - 1] == TILE_WALL) {
                    DrawRectangle(px, py, 6, sz, (Color){8, 10, 14, 115});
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

                DrawRectangle(px, py, sz, sz, (Color){36, 44, 58, 255});
                if (!wall_up)    DrawRectangle(px, py, sz, 3, (Color){92, 108, 134, 255});
                if (!wall_down)  DrawRectangle(px, py + sz - 4, sz, 4, (Color){14, 18, 25, 255});
                if (!wall_left)  DrawRectangle(px, py, 2, sz, (Color){70, 84, 106, 255});
                if (!wall_right) DrawRectangle(px + sz - 2, py, 2, sz, (Color){18, 22, 30, 255});
            } else if (t == TILE_DOOR_CLOSED || t == TILE_DOOR_OPEN) {
                bool vertical = (y > 0 && map->tiles[y - 1][x] == TILE_WALL) ||
                                (y + 1 < map->height && map->tiles[y + 1][x] == TILE_WALL);
                bool closed = (t == TILE_DOOR_CLOSED);

                if (vertical) {
                    DrawRectangle(px + 10, py, 12, 4, (Color){95, 105, 120, 255});
                    DrawRectangle(px + 10, py + sz - 4, 12, 4, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 12, py + 4, 8, sz - 8, (Color){210, 125, 45, 255});
                        DrawRectangleLines(px + 12, py + 4, 8, sz - 8, (Color){255, 185, 95, 255});
                    } else {
                        DrawRectangle(px + 12, py + 3, 14, 5, (Color){155, 95, 42, 210});
                    }
                } else {
                    DrawRectangle(px, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    DrawRectangle(px + sz - 4, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 4, py + 12, sz - 8, 8, (Color){210, 125, 45, 255});
                        DrawRectangleLines(px + 4, py + 12, sz - 8, 8, (Color){255, 185, 95, 255});
                    } else {
                        DrawRectangle(px + 3, py + 12, 5, 14, (Color){155, 95, 42, 210});
                    }
                }
            } else if (t == TILE_VAULT_DOOR) {
                DrawRectangle(px + 4, py + 2, sz - 8, sz - 4, (Color){70, 78, 92, 255});
                DrawRectangleLinesEx((Rectangle){(float)px + 4, (float)py + 2, (float)sz - 8, (float)sz - 4},
                                     2.0f, GOLD);
                DrawCircle(px + sz / 2, py + sz / 2, 6.0f, (Color){38, 44, 54, 255});
                DrawCircleLines(px + sz / 2, py + sz / 2, 6.0f, GOLD);

                if (world->vault_drill > 0.0f && !world->vault_opened) {
                    DrawRectangle(px - 6, py - 10, 44, 6, BLACK);
                    DrawRectangle(px - 5, py - 9, (int)(42.0f * world->vault_drill), 4, ORANGE);
                }
            }
        }
    }
}

static void draw_ripples_and_security(const WorldState *world) {
    for (int r = 0; r < MAX_RIPPLES; ++r) {
        const SoundRipple *rp = &world->ripples[r];
        if (rp->alpha <= 0.0f) continue;
        unsigned char a = (unsigned char)(rp->alpha * 210.0f);
        Color col = rp->is_emp ? (Color){130, 210, 255, a} : (Color){255, 200, 90, a};
        DrawCircleLines((int)rp->pos.x, (int)rp->pos.y, rp->radius, col);
        if (rp->radius > 14.0f) {
            DrawCircleLines((int)rp->pos.x, (int)rp->pos.y, rp->radius - 8.0f, color_with_alpha(col, a / 2));
        }
    }

    for (int l = 0; l < world->laser_count; ++l) {
        const SecurityLaser *ls = &world->lasers[l];
        Vector2 s = {ls->start.x, ls->start.y};
        Vector2 e = {ls->end.x, ls->end.y};
        DrawCircleV(s, 4.0f, DARKGRAY);
        DrawCircleV(e, 4.0f, DARKGRAY);
        if (ls->disabled_timer > 0.0f) {
            DrawLineEx(s, e, 1.5f, (Color){90, 170, 230, 90});
        } else if (ls->active) {
            DrawLineEx(s, e, 6.0f, (Color){255, 45, 65, 65});
            DrawLineEx(s, e, 2.0f, (Color){255, 95, 115, 245});
        } else {
            DrawLineEx(s, e, 1.0f, (Color){255, 70, 90, 45});
        }
    }

    for (int c = 0; c < world->camera_count; ++c) {
        const SecurityCamera *cam = &world->cameras[c];
        if (cam->disabled_timer <= 0.0f) {
            Color c_col = cam->alerting ? (Color){255, 50, 50, 78} : (Color){180, 120, 255, 36};
            draw_vision_cone(&world->map, cam->pos, cam->current_angle, cam->vision_fov, cam->vision_range, c_col);
        }
        /* Cuerpo realista de camara domo con lente */
        Color body = (cam->disabled_timer > 0.0f) ? DARKGRAY : (cam->alerting ? RED : (Color){52, 60, 78, 255});
        DrawCircleV((Vector2){cam->pos.x, cam->pos.y}, 7.0f, body);
        DrawCircleLines((int)cam->pos.x, (int)cam->pos.y, 7.0f, WHITE);
        Vector2 lens = {cam->pos.x + cosf(cam->current_angle) * 6.0f, cam->pos.y + sinf(cam->current_angle) * 6.0f};
        DrawCircleV(lens, 2.5f, (cam->disabled_timer > 0.0f) ? GRAY : (cam->alerting ? RED : VIOLET));
        if (cam->disabled_timer > 0.0f) {
            DrawText("EMP", (int)cam->pos.x - 10, (int)cam->pos.y - 18, 10, SKYBLUE);
        }
    }

    for (int i = 0; i < world->guard_count; ++i) {
        const Guard *g = &world->guards[i];
        if (g->state == GUARD_UNCONSCIOUS) {
            /* Cuerpo tendido en el suelo */
            float c = cosf(g->facing_angle), s = sinf(g->facing_angle);
            Vector2 p1 = {g->pos.x - c * 11.0f, g->pos.y - s * 11.0f};
            Vector2 p2 = {g->pos.x + c * 11.0f, g->pos.y + s * 11.0f};
            DrawLineEx(p1, p2, 9.0f, (Color){36, 54, 86, 210});
            DrawCircleV(p2, 4.8f, (Color){165, 145, 130, 210});
            DrawText("ZZZ", (int)g->pos.x - 10, (int)g->pos.y - 18, 10, SKYBLUE);
            continue;
        }

        Color cone_color   = (Color){90, 195, 255, 44};
        Color jacket_color = g->armored ? (Color){125, 34, 46, 255} : (Color){32, 78, 148, 255};
        Color trim_color   = g->armored ? (Color){175, 52, 68, 255} : (Color){52, 114, 195, 255};
        Color head_color   = g->armored ? (Color){44, 48, 58, 255}  : (Color){26, 46, 84, 255};

        if (g->state == GUARD_SUSPICIOUS) {
            cone_color = (Color){245, 195, 50, 64};
        } else if (g->state == GUARD_ALERT) {
            cone_color = (Color){245, 55, 55, 80};
        }

        draw_vision_cone(&world->map, g->pos, g->facing_angle, g->vision_fov, g->vision_range, cone_color);
        draw_humanoid_topdown(g->pos, g->facing_angle, g->walk_cycle,
                              jacket_color, trim_color, head_color,
                              g->armored ? 5 : 4, false, 0.0f);
    }
}

static void draw_smart_guidance(const WorldState *world) {
    if (world->mode != SIM_RUNNING) return;

    float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 5.0f);

    Vec2 target_pos = {0};
    const char *target_tag = NULL;
    Color target_col = SKYBLUE;

    if (!sim_all_terminals_hacked(world)) {
        for (int t = 0; t < world->terminal_count; ++t) {
            if (!world->terminals[t].hacked) {
                target_pos = world->terminals[t].pos;
                break;
            }
        }
        target_tag = "1. SERVIDOR";
        target_col = SKYBLUE;
    } else if (!world->vault_opened) {
        target_pos = (Vec2){18.5f * TILE_SIZE, 12.5f * TILE_SIZE};
        target_tag = "2. BOVEDA";
        target_col = ORANGE;
    } else if (world->total_cash == 0) {
        target_pos = world->loot[0].pos;
        target_tag = "3. BOTIN";
        target_col = GOLD;
    } else {
        target_pos = (Vec2){26.0f * TILE_SIZE, 3.0f * TILE_SIZE};
        target_tag = "4. SALIDA";
        target_col = GREEN;
    }

    if (target_tag != NULL) {
        DrawCircleLines((int)target_pos.x, (int)target_pos.y, 18.0f + 5.0f * pulse, target_col);
        DrawText(target_tag, (int)target_pos.x - 28, (int)target_pos.y - 30, 10, target_col);
    }

    const Agent *a = &world->agents[world->active_agent_idx];
    if (a->extracted) return;

    const char *hint = NULL;
    Color hint_col = RAYWHITE;

    int gx = (int)floorf(a->pos.x / TILE_SIZE);
    int gy = (int)floorf(a->pos.y / TILE_SIZE);
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            int nx = gx + dx, ny = gy + dy;
            if (!map_in_bounds(&world->map, nx, ny)) continue;
            if (world->map.tiles[ny][nx] == TILE_DOOR_CLOSED) {
                hint = "[E] Abrir puerta";
                hint_col = (Color){255, 200, 110, 255};
            }
        }
    }

    if (a->role == ROLE_INFILTRATOR && a->ability_cooldown <= 0.0f) {
        for (int i = 0; i < world->guard_count; ++i) {
            const Guard *g = &world->guards[i];
            if (g->state == GUARD_UNCONSCIOUS || g->state == GUARD_ALERT) continue;
            float dx = a->pos.x - g->pos.x;
            float dy = a->pos.y - g->pos.y;
            if (dx * dx + dy * dy <= 42.0f * 42.0f) {
                hint = g->armored ? "Blindado: Usa [F] Senuelo" : "[Q] Noquear guardia";
                hint_col = g->armored ? ORANGE : GREEN;
            }
        }
    }

    float vdx = a->pos.x - 18.5f * TILE_SIZE;
    float vdy = a->pos.y - 12.5f * TILE_SIZE;
    if (!world->vault_opened && (vdx * vdx + vdy * vdy <= 52.0f * 52.0f)) {
        if (!sim_all_terminals_hacked(world)) {
            hint = "Bloqueada: Hackear SRV";
            hint_col = RED;
        } else if (a->role == ROLE_BREACHER) {
            hint = "[Q] Taladrar boveda";
            hint_col = ORANGE;
        } else {
            hint = "Usa al [3] Breacher";
            hint_col = ORANGE;
        }
    }

    for (int l = 0; l < world->loot_count; ++l) {
        if (world->loot[l].collected) continue;
        float ldx = a->pos.x - world->loot[l].pos.x;
        float ldy = a->pos.y - world->loot[l].pos.y;
        if (ldx * ldx + ldy * ldy <= 28.0f * 28.0f) {
            hint = "[E] Recoger botin";
            hint_col = GOLD;
        }
    }

    if (hint != NULL) {
        int tw = MeasureText(hint, 11);
        int bx = (int)a->pos.x - tw / 2 - 5;
        int by = (int)a->pos.y - 30;
        DrawRectangle(bx, by, tw + 10, 16, (Color){10, 14, 22, 225});
        DrawRectangleLines(bx, by, tw + 10, 16, hint_col);
        DrawText(hint, bx + 5, by + 3, 11, hint_col);
    }
}

static void draw_objectives_and_agents(const WorldState *world) {
    float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 6.0f);

    for (int i = 0; i < world->terminal_count; ++i) {
        const Terminal *t = &world->terminals[i];
        int rx = (int)(t->pos.x - t->radius);
        int ry = (int)(t->pos.y - t->radius);
        int rw = (int)(t->radius * 2.0f);

        Color frame_col = t->hacked ? (Color){60, 230, 135, 255} : (Color){55, 195, 245, 255};
        DrawRectangle(rx, ry, rw, rw, (Color){18, 46, 68, 255});
        DrawRectangleLinesEx((Rectangle){(float)rx, (float)ry, (float)rw, (float)rw}, 2.0f, frame_col);
        DrawText("SRV", rx + 4, ry + 8, 9, frame_col);

        if (!t->hacked && t->hack_progress > 0.0f) {
            int bar_w = 36;
            DrawRectangle((int)t->pos.x - bar_w / 2, (int)(t->pos.y - t->radius - 10.0f),
                          (int)((float)bar_w * t->hack_progress), 5, GREEN);
        }
    }

    for (int l = 0; l < world->loot_count; ++l) {
        if (world->loot[l].collected) continue;
        Vec2 p = world->loot[l].pos;
        /* Lingotes de oro apilados en 3D simulado */
        DrawRectangle((int)p.x - 10, (int)p.y - 5, 20, 12, (Color){185, 135, 20, 255});
        DrawRectangle((int)p.x - 8, (int)p.y - 8, 16, 10, GOLD);
        DrawRectangleLines((int)p.x - 8, (int)p.y - 8, 16, 10, YELLOW);
    }

    for (int i = 0; i < world->agent_count; ++i) {
        const Agent *a = &world->agents[i];
        if (a->extracted) continue;

        bool is_active = (i == (int)world->active_agent_idx) && (world->mode != SIM_PLANNING);

        Color jacket = (a->role == ROLE_INFILTRATOR) ? (Color){32, 135, 78, 255}
                     : (a->role == ROLE_HACKER)      ? (Color){115, 58, 175, 255}
                                                     : (Color){185, 92, 32, 255};
        Color trim   = (a->role == ROLE_INFILTRATOR) ? (Color){65, 210, 125, 255}
                     : (a->role == ROLE_HACKER)      ? (Color){175, 95, 245, 255}
                                                     : (Color){240, 140, 50, 255};
        Color head   = (a->role == ROLE_INFILTRATOR) ? (Color){28, 34, 42, 255}
                     : (a->role == ROLE_HACKER)      ? (Color){48, 36, 72, 255}
                                                     : (Color){72, 46, 30, 255};

        draw_humanoid_topdown(a->pos, a->facing_angle, a->walk_cycle,
                              jacket, trim, head, i + 1, is_active, pulse);

        /* Etiqueta numerica discreta sobre el hombro */
        DrawText(TextFormat("%d", i + 1), (int)a->pos.x - 13, (int)a->pos.y - 16, 10, trim);

        if (a->carrying_loot) {
            DrawRectangle((int)a->pos.x + 7, (int)a->pos.y - 10, 8, 6, GOLD);
        }
    }
}

static void draw_side_panel(const WorldState *world, int panel_x, int panel_h) {
    DrawRectangle(panel_x, 0, PANEL_W, panel_h, (Color){14, 18, 26, 255});
    DrawLine(panel_x, 0, panel_x, panel_h, (Color){52, 64, 84, 255});

    int x = panel_x + 14;
    int w = PANEL_W - 28;

    if (world->mode == SIM_PLANNING) {
        DrawText(TextFormat("GOLPE %d: %s", world->level_id,
                            (world->level_id == 1) ? "BANCO CENTRAL" : "RESERVA FEDERAL"),
                 x, 14, 15, SKYBLUE);
        DrawText(TextFormat("CUENTA OFFSHORE: $%d", world->career_cash), x, 34, 12, GOLD);

        DrawText("1. ELIGE EL ENFOQUE [1 / 2]", x, 58, 12, LIGHTGRAY);

        bool ghost = (world->approach == APPROACH_GHOST);
        DrawRectangle(x, 76, w, 74, ghost ? (Color){18, 56, 48, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 76.0f, (float)w, 74.0f}, ghost ? 2.0f : 1.0f, ghost ? GREEN : GRAY);
        DrawText("[1] SIGILO FANTASMA", x + 10, 84, 13, ghost ? GREEN : RAYWHITE);
        DrawText("+ 4 Senuelos | +25% Bonus Botin", x + 10, 104, 11, (Color){180, 230, 200, 255});
        DrawText("- Si saltas alarma: SWAT en 30s", x + 10, 122, 11, (Color){240, 150, 150, 255});

        DrawRectangle(x, 158, w, 74, !ghost ? (Color){68, 38, 18, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 158.0f, (float)w, 74.0f}, !ghost ? 2.0f : 1.0f, !ghost ? ORANGE : GRAY);
        DrawText("[2] ASALTO COORDINADO", x + 10, 166, 13, !ghost ? ORANGE : RAYWHITE);
        DrawText("+ SWAT tarda 75s | Taladro rapido", x + 10, 186, 11, (Color){250, 215, 170, 255});
        DrawText("- Guardias patrullan mas rapido", x + 10, 204, 11, (Color){240, 150, 150, 255});

        DrawText("2. PUNTO DE ENTRADA [A / D]", x, 254, 12, LIGHTGRAY);
        bool west = (world->entry == ENTRY_WEST_ALLEY);

        DrawRectangle(x, 274, w, 62, west ? (Color){24, 42, 68, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 274.0f, (float)w, 62.0f}, west ? 2.0f : 1.0f, west ? SKYBLUE : GRAY);
        DrawText("[A] ACCESO OESTE", x + 10, 282, 13, west ? SKYBLUE : RAYWHITE);
        DrawText("Entrada segura. Camino mas largo.", x + 10, 302, 11, LIGHTGRAY);

        DrawRectangle(x, 344, w, 62, !west ? (Color){24, 42, 68, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 344.0f, (float)w, 62.0f}, !west ? 2.0f : 1.0f, !west ? SKYBLUE : GRAY);
        DrawText("[D] CONDUCTO SUR", x + 10, 352, 13, !west ? SKYBLUE : RAYWHITE);
        DrawText("Directo frente a la boveda.", x + 10, 372, 11, LIGHTGRAY);

        DrawText("OBJETIVOS:", x, 424, 12, GOLD);
        DrawText(world->level_id == 1 ? "1. Hackear SRV con [2] Hacker" : "1. Hackear LOS 2 SRV con [2]",
                 x, 444, 11, RAYWHITE);
        DrawText("2. Perforar boveda con [3] + [Q]", x, 462, 11, RAYWHITE);
        DrawText("3. Tomar botin [E] y salir", x, 480, 11, RAYWHITE);

        DrawRectangle(x, 524, w, 52, (Color){24, 105, 62, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 524.0f, (float)w, 52.0f}, 2.0f, GREEN);
        DrawText("INICIAR GOLPE [ENTER]", x + 36, 542, 15, WHITE);
    } else {
        DrawText(TextFormat("GOLPE %d - OBJETIVOS", world->level_id), x, 14, 15, GOLD);

        bool step1 = sim_all_terminals_hacked(world);
        bool step2 = world->vault_opened;
        bool step3 = (world->total_cash > 0);

        DrawText(step1 ? "[OK] 1. Servidores hackeados" : "[ ] 1. Hackear servidores (SRV)",
                 x, 42, 12, step1 ? GREEN : SKYBLUE);
        DrawText(step2 ? "[OK] 2. Boveda perforada" : "[ ] 2. Taladrar boveda ([3] + [Q])",
                 x, 62, 12, step2 ? GREEN : (step1 ? ORANGE : GRAY));
        DrawText(step3 ? "[OK] 3. Botin asegurado" : "[ ] 3. Recoger botin ([E])",
                 x, 82, 12, step3 ? GREEN : (step2 ? GOLD : GRAY));
        DrawText("[ ] 4. Llevar equipo a SALIDA",
                 x, 102, 12, step3 ? GREEN : GRAY);

        DrawLine(x, 126, x + w, 126, (Color){45, 55, 72, 255});
        DrawText("ESPECIALISTAS [1 / 2 / 3]", x, 138, 13, LIGHTGRAY);

        const char *names[3] = {"1. MASTERMIND", "2. HACKER", "3. BREACHER"};
        const char *roles[3] = {"[Q] Noquea guardias sin casco", "[Q] EMP apaga camaras y laseres", "[Q] Taladra puerta de boveda"};
        Color cols[3]        = {{65, 210, 125, 255}, {175, 95, 245, 255}, {240, 140, 50, 255}};

        for (int i = 0; i < world->agent_count; ++i) {
            int cy = 162 + i * 70;
            bool active = (i == (int)world->active_agent_idx);
            DrawRectangle(x, cy, w, 60, active ? (Color){26, 33, 46, 255} : (Color){19, 23, 32, 255});
            DrawRectangleLinesEx((Rectangle){(float)x, (float)cy, (float)w, 60.0f}, active ? 2.0f : 1.0f,
                                 active ? YELLOW : (Color){48, 56, 70, 255});

            DrawCircle(x + 16, cy + 19, 7.0f, cols[i]);
            DrawText(names[i], x + 30, cy + 11, 13, RAYWHITE);
            DrawText(roles[i], x + 12, cy + 34, 11, LIGHTGRAY);

            if (world->agents[i].extracted) {
                DrawText("A SALVO", x + w - 62, cy + 11, 11, GREEN);
            } else if (world->agents[i].ability_cooldown > 0.0f) {
                DrawText(TextFormat("%.1fs", world->agents[i].ability_cooldown), x + w - 42, cy + 11, 11, ORANGE);
            } else {
                DrawText("LISTO", x + w - 48, cy + 11, 11, GREEN);
            }
        }

        DrawRectangle(x, 384, w, 48, (Color){26, 30, 22, 255});
        DrawRectangleLines(x, 384, w, 48, GOLD);
        DrawText(TextFormat("BOTIN: $%d", world->total_cash), x + 12, 392, 15, GOLD);
        DrawText(TextFormat("TOTAL CAMPANA: $%d", world->career_cash), x + 12, 412, 11, LIGHTGRAY);

        DrawText("CONTROLES RAPIDOS:", x, 446, 12, SKYBLUE);
        DrawText("[WASD] Mover | [1/2/3] Agente", x, 466, 11, LIGHTGRAY);
        DrawText("[E] Abrir/Cerrar puerta / Oro", x, 484, 11, LIGHTGRAY);
        DrawText("[Q] Habilidad de rol", x, 502, 11, LIGHTGRAY);
        DrawText(TextFormat("[F] Lanzar senuelo (%d rest.)", world->decoys_left), x, 520, 11, YELLOW);
        DrawText("[SPACE] Pausa | [R] Reiniciar", x, 538, 11, LIGHTGRAY);
    }
}

void ui_render(const WorldState *world) {
    const int map_w     = world->map.width * (int)TILE_SIZE;
    const int map_h     = world->map.height * (int)TILE_SIZE;
    const int virtual_w = map_w + PANEL_W;
    const int virtual_h = TOP_BAR_H + map_h + 12;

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

    DrawRectangle(0, 0, map_w, TOP_BAR_H, (Color){14, 18, 26, 255});
    DrawText(world->radio_msg, 12, 11, 13, (world->heat == HEAT_LOCKDOWN) ? RED : SKYBLUE);

    if (world->mode == SIM_PLANNING) {
        DrawText(TextFormat("GOLPE %d/2", world->level_id), map_w - 88, 11, 13, YELLOW);
    } else if (world->heat == HEAT_LOCKDOWN) {
        DrawText(TextFormat("SWAT: %.1fs", world->swat_timer), map_w - 110, 10, 15, RED);
    } else {
        DrawText("SIGILO", map_w - 65, 11, 13, GREEN);
    }

    Camera2D map_cam = cam;
    map_cam.offset.y += (float)TOP_BAR_H * scale;
    BeginMode2D(map_cam);

    draw_map(world);
    draw_ripples_and_security(world);
    draw_objectives_and_agents(world);
    draw_smart_guidance(world);

    if (world->mode == SIM_PLANNING) {
        DrawRectangle(0, 0, map_w, map_h, (Color){15, 45, 85, 45});
        DrawText("ACCESO OESTE", 24, 12, 11, SKYBLUE);
        DrawText("CONDUCTO SUR", 336, map_h - 24, 11, SKYBLUE);
    } else if (world->mode == SIM_PAUSED) {
        DrawRectangle(0, 0, map_w, map_h, (Color){10, 12, 18, 120});
        DrawText("PAUSA TACTICA [SPACE]", map_w / 2 - 125, map_h / 2 - 12, 22, YELLOW);
    } else if (world->mode == SIM_REPLAY) {
        DrawText(TextFormat("REPLAY %u/%u", world->replay.playback_cursor, world->replay.total_ticks),
                 14, map_h - 24, 14, SKYBLUE);
    } else if (world->mode == SIM_VICTORY) {
        DrawRectangle(0, 0, map_w, map_h, (Color){10, 34, 24, 215});
        DrawText(TextFormat("GOLPE %d COMPLETADO - RANGO [%c]", world->level_id, world->final_rank),
                 map_w / 2 - 230, map_h / 2 - 58, 25, GREEN);
        DrawText(TextFormat("Botin del golpe: $%d  |  Tiempo: %.1fs  |  Neutralizaciones: %d",
                            world->total_cash, (float)world->tick * FIXED_DT, world->takedowns_count),
                 map_w / 2 - 230, map_h / 2 - 22, 14, GOLD);
        DrawText(world->level_id == 1
                     ? "[N] Siguiente Golpe: RESERVA FEDERAL ($5.2M)  |  [P] Replay  |  [R] Repetir"
                     : "[N] Volver al Banco Central  |  [P] Ver Replay  |  [R] Nuevo Golpe",
                 map_w / 2 - 255, map_h / 2 + 16, 14, RAYWHITE);
    } else if (world->mode == SIM_DEFEAT) {
        DrawRectangle(0, 0, map_w, map_h, (Color){44, 12, 14, 205});
        DrawText("GOLPE FALLIDO", map_w / 2 - 105, map_h / 2 - 24, 28, RED);
        DrawText("[P] Ver Replay | [R] Reintentar", map_w / 2 - 115, map_h / 2 + 12, 15, RAYWHITE);
    }

    EndMode2D();

    BeginMode2D(cam);
    draw_side_panel(world, map_w, virtual_h);
    EndMode2D();

    EndDrawing();
}