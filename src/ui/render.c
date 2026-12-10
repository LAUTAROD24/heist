#include "ui/render.h"
#include <math.h>
#include <raylib.h>
#include <stdio.h>

#define PANEL_W 320
#define TOP_BAR_H 36

static Texture2D menu_tex[4] = {0};
static Texture2D load_tex[4] = {0};
static bool textures_initialized = false;

static Color color_with_alpha(Color c, unsigned char a) {
    c.a = a;
    return c;
}

static Texture2D load_texture_with_fallback(const char *jpg_path, const char *png_path) {
    if (jpg_path != NULL && FileExists(jpg_path)) {
        return LoadTexture(jpg_path);
    }
    if (png_path != NULL && FileExists(png_path)) {
        return LoadTexture(png_path);
    }
    Texture2D empty = {0};
    return empty;
}

static void ensure_textures_loaded(void) {
    if (textures_initialized) return;

    const char *menu_jpg[4] = {
        "assets/menu/level_0.jpg",
        "assets/menu/level_1.jpg",
        "assets/menu/level_2.jpg",
        "assets/menu/level_3.jpg"
    };
    const char *menu_png[4] = {
        "assets/menu/level_0.png",
        "assets/menu/level_1.png",
        "assets/menu/level_2.png",
        "assets/menu/level_3.png"
    };
    const char *load_jpg[4] = {
        "assets/loading/load_0.jpg",
        "assets/loading/load_1.jpg",
        "assets/loading/load_2.jpg",
        "assets/loading/load_3.jpg"
    };
    const char *load_png[4] = {
        "assets/loading/load_0.png",
        "assets/loading/load_1.png",
        "assets/loading/load_2.png",
        "assets/loading/load_3.png"
    };

    for (int i = 0; i < 4; ++i) {
        menu_tex[i] = load_texture_with_fallback(menu_jpg[i], menu_png[i]);
        load_tex[i] = load_texture_with_fallback(load_jpg[i], load_png[i]);
    }
    textures_initialized = true;
}

static void get_agent_palette(AgentRole role, uint8_t skin_id,
                              Color *jacket, Color *trim, Color *head,
                              const char **role_name, const char **skin_name, const char **desc) {
    if (role == ROLE_INFILTRATOR) {
        *role_name = "1. MASTERMIND";
        *desc      = "Infiltracion rapida, takedown silencioso [Q] y 35% menos deteccion.";
        if (skin_id == 0) {
            *jacket    = (Color){32, 135, 78, 255};
            *trim      = (Color){65, 210, 125, 255};
            *head      = (Color){28, 34, 42, 255};
            *skin_name = "Shadow Ops";
        } else {
            *jacket    = (Color){24, 52, 98, 255};
            *trim      = (Color){85, 165, 245, 255};
            *head      = (Color){22, 26, 36, 255};
            *skin_name = "Midnight Suit";
        }
    } else if (role == ROLE_HACKER) {
        *role_name = "2. HACKER";
        *desc      = "Hackeo 1.65x mas veloz en SRV y pulso EMP [Q] que apaga camaras y laseres.";
        if (skin_id == 0) {
            *jacket    = (Color){115, 58, 175, 255};
            *trim      = (Color){175, 95, 245, 255};
            *head      = (Color){48, 36, 72, 255};
            *skin_name = "Cyber Violet";
        } else {
            *jacket    = (Color){215, 224, 236, 255};
            *trim      = (Color){60, 210, 235, 255};
            *head      = (Color){36, 44, 58, 255};
            *skin_name = "Ghost Protocol";
        }
    } else if (role == ROLE_BREACHER) {
        *role_name = "3. BREACHER";
        *desc      = "Taladro termico [Q] para bovedas y blindaje capaz de empujar guardias pesados.";
        if (skin_id == 0) {
            *jacket    = (Color){185, 92, 32, 255};
            *trim      = (Color){240, 140, 50, 255};
            *head      = (Color){72, 46, 30, 255};
            *skin_name = "Hazard Orange";
        } else {
            *jacket    = (Color){64, 70, 82, 255};
            *trim      = (Color){220, 68, 68, 255};
            *head      = (Color){34, 38, 46, 255};
            *skin_name = "Heavy Carbon";
        }
    } else {
        *role_name = "4. GHOST LOGISTICS";
        *desc      = "Emisor holosonico [Q] sin gastar granadas [F] y carga botin sin perder velocidad.";
        if (skin_id == 0) {
            *jacket    = (Color){155, 132, 86, 255};
            *trim      = (Color){228, 198, 134, 255};
            *head      = (Color){62, 52, 34, 255};
            *skin_name = "Tactical Sand";
        } else {
            *jacket    = (Color){34, 88, 142, 255};
            *trim      = (Color){92, 205, 235, 255};
            *head      = (Color){24, 38, 56, 255};
            *skin_name = "Stealth Cobalt";
        }
    }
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

static void draw_humanoid_topdown(Vec2 pos, float angle, float walk_cycle,
                                  Color jacket_col, Color trim_col, Color head_col,
                                  int gear_type, bool is_selected, float pulse) {
    float c = cosf(angle);
    float s = sinf(angle);
    float rx = -s;
    float ry =  c;
    float swing = sinf(walk_cycle) * 3.8f;

    if (is_selected) {
        DrawCircleLines((int)pos.x, (int)pos.y, 16.5f + 2.0f * pulse, YELLOW);
    }

    DrawCircle((int)(pos.x + 2.5f), (int)(pos.y + 3.5f), 11.5f, (Color){6, 8, 12, 135});

    Vector2 foot_l = {pos.x - rx * 4.5f + c * swing, pos.y - ry * 4.5f + s * swing};
    Vector2 foot_r = {pos.x + rx * 4.5f - c * swing, pos.y + ry * 4.5f - s * swing};
    DrawCircleV(foot_l, 3.2f, (Color){18, 20, 26, 255});
    DrawCircleV(foot_r, 3.2f, (Color){18, 20, 26, 255});

    Vector2 shoulder_l = {pos.x - rx * 8.5f, pos.y - ry * 8.5f};
    Vector2 shoulder_r = {pos.x + rx * 8.5f, pos.y + ry * 8.5f};
    Vector2 hand_l     = {shoulder_l.x + c * (6.5f - swing * 0.5f), shoulder_l.y + s * (6.5f - swing * 0.5f)};
    Vector2 hand_r     = {shoulder_r.x + c * (6.5f + swing * 0.5f), shoulder_r.y + s * (6.5f + swing * 0.5f)};

    DrawLineEx(shoulder_l, hand_l, 4.2f, jacket_col);
    DrawLineEx(shoulder_r, hand_r, 4.2f, jacket_col);
    DrawCircleV(hand_l, 2.5f, (Color){215, 175, 145, 255});
    DrawCircleV(hand_r, 2.5f, (Color){215, 175, 145, 255});

    if (gear_type == 1) {
        Vector2 tip = {hand_r.x + c * 5.5f, hand_r.y + s * 5.5f};
        DrawLineEx(hand_r, tip, 2.0f, LIGHTGRAY);
    } else if (gear_type == 2) {
        Vector2 pack = {pos.x - c * 6.5f, pos.y - s * 6.5f};
        DrawCircleV(pack, 5.2f, (Color){32, 38, 54, 255});
        DrawCircleLines((int)pack.x, (int)pack.y, 5.2f, SKYBLUE);
    } else if (gear_type == 3) {
        Vector2 drill_base = {pos.x + c * 7.0f, pos.y + s * 7.0f};
        Vector2 drill_tip  = {pos.x + c * 15.0f, pos.y + s * 15.0f};
        DrawLineEx(drill_base, drill_tip, 4.5f, DARKGRAY);
        DrawCircleV(drill_tip, 2.2f, ORANGE);
    } else if (gear_type == 4) {
        Vector2 beacon = {pos.x - c * 5.5f, pos.y - s * 5.5f};
        DrawCircleV(beacon, 4.5f, (Color){24, 58, 86, 255});
        DrawCircleLines((int)beacon.x, (int)beacon.y, 4.5f, GOLD);
    } else if (gear_type == 5 || gear_type == 6) {
        Vector2 lamp = {shoulder_r.x + c * 4.0f, shoulder_r.y + s * 4.0f};
        DrawCircleV(lamp, 2.2f, (Color){255, 245, 190, 255});
    }

    DrawLineEx(shoulder_l, shoulder_r, 9.5f, jacket_col);
    DrawCircleV(shoulder_l, 4.6f, trim_col);
    DrawCircleV(shoulder_r, 4.6f, trim_col);

    Vector2 chest = {pos.x + c * 1.5f, pos.y + s * 1.5f};
    DrawCircleV(chest, 6.2f, trim_col);

    Vector2 head = {pos.x + c * 2.2f, pos.y + s * 2.2f};
    DrawCircleV(head, 5.4f, head_col);
    DrawCircleLines((int)head.x, (int)head.y, 5.4f, (Color){18, 22, 30, 220});

    Vector2 visor_l = {head.x + c * 3.5f - rx * 3.0f, head.y + s * 3.5f - ry * 3.0f};
    Vector2 visor_r = {head.x + c * 3.5f + rx * 3.0f, head.y + s * 3.5f + ry * 3.0f};
    Color visor_col = (gear_type == 2) ? SKYBLUE : (gear_type == 6 ? GOLD : (Color){230, 240, 255, 220});
    DrawLineEx(visor_l, visor_r, 2.2f, visor_col);
}

static void draw_texture_cover(Texture2D tex, Rectangle box) {
    float tex_w = (float)tex.width;
    float tex_h = (float)tex.height;
    float box_ratio = box.width / box.height;
    float tex_ratio = tex_w / tex_h;

    Rectangle src = {0.0f, 0.0f, tex_w, tex_h};
    if (tex_ratio > box_ratio) {
        float crop_w = tex_h * box_ratio;
        src.x = (tex_w - crop_w) * 0.5f;
        src.width = crop_w;
    } else if (tex_ratio < box_ratio) {
        float crop_h = tex_w / box_ratio;
        src.y = (tex_h - crop_h) * 0.5f;
        src.height = crop_h;
    }

    DrawTexturePro(tex, src, box, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
}

static void draw_heist_artwork(int level_id, Rectangle box, float t, bool is_loading) {
    if (level_id < 0 || level_id > 3) level_id = 1;

    DrawRectangleRec(box, (Color){14, 19, 29, 255});

    Texture2D tex = is_loading ? load_tex[level_id] : menu_tex[level_id];
    if (tex.id == 0) {
        tex = is_loading ? menu_tex[level_id] : load_tex[level_id];
    }

    if (tex.id != 0) {
        draw_texture_cover(tex, box);
        DrawRectangleLinesEx(box, 1.5f, (Color){90, 112, 145, 220});
        return;
    }

    /* Respaldo vectorial si todavia no pegaste la imagen en assets/ */
    DrawRectangleLinesEx(box, 1.5f, (Color){58, 74, 98, 255});
    float cx = box.x + box.width * 0.5f;
    float cy = box.y + box.height * 0.55f;

    if (level_id == 0) {
        for (int i = 1; i <= 3; ++i) {
            DrawCircleLines((int)cx, (int)cy, (float)i * 22.0f + sinf(t * 2.0f) * 2.0f,
                            (Color){65, 210, 125, (unsigned char)(140 - i * 28)});
        }
    } else if (level_id == 1) {
        DrawCircle((int)cx, (int)cy, 32.0f, (Color){44, 52, 68, 255});
        DrawCircleLines((int)cx, (int)cy, 32.0f, GOLD);
    } else if (level_id == 2) {
        DrawLineEx((Vector2){box.x + 12, cy - 18}, (Vector2){box.x + box.width - 12, cy + 18}, 2.5f, RED);
        DrawRectangle((int)cx - 16, (int)cy - 8, 32, 16, GOLD);
    } else {
        DrawCircleLines((int)cx, (int)cy, 34.0f + sinf(t * 4.0f) * 3.0f, SKYBLUE);
    }
}

static void draw_main_menu(const WorldState *world, int w, int h) {
    float t = (float)GetTime();
    ClearBackground((Color){9, 12, 18, 255});

    for (int gx = 0; gx < w; gx += 48) {
        DrawLine(gx, 0, gx, h, (Color){20, 27, 38, 120});
    }
    for (int gy = 0; gy < h; gy += 48) {
        DrawLine(0, gy, w, gy, (Color){20, 27, 38, 120});
    }

    DrawText("SYNDICATE OPS // TACTICAL HEIST ENGINE", 36, 22, 24, RAYWHITE);
    DrawText(TextFormat("CUENTA OFFSHORE: $%d   |   [0-3] ELEGIR GOLPE   |   [ENTER] INICIAR   |   [T] AGENTES Y SKINS",
                        world->career_cash),
             36, 52, 13, GOLD);

    int card_w = (w - 108) / 4;
    if (card_w < 190) card_w = 190;
    int card_h = h - 156;
    if (card_h < 280) card_h = 280;

    for (int lvl = 0; lvl < 4; ++lvl) {
        int cx = 36 + lvl * (card_w + 12);
        int cy = 84;
        bool selected = (world->selected_level == lvl);

        Color bg = selected ? (Color){22, 34, 52, 255} : (Color){15, 20, 30, 240};
        Color border = selected ? GOLD : (Color){48, 60, 80, 255};

        DrawRectangle(cx, cy, card_w, card_h, bg);
        DrawRectangleLinesEx((Rectangle){(float)cx, (float)cy, (float)card_w, (float)card_h},
                             selected ? 2.5f : 1.2f, border);

        Rectangle art = {(float)cx + 10, (float)cy + 10, (float)card_w - 20, 142.0f};
        draw_heist_artwork(lvl, art, t, false);

        DrawText(TextFormat("[%d] %s", lvl, sim_level_title(lvl)), cx + 12, cy + 162, 13,
                 selected ? GOLD : SKYBLUE);
        DrawText(sim_level_difficulty(lvl), cx + 12, cy + 182, 11,
                 (lvl == 0) ? GREEN : ((lvl == 3) ? RED : ORANGE));
        DrawText(TextFormat("BOTIN BASE: $%d", sim_level_payout(lvl)), cx + 12, cy + 202, 12, RAYWHITE);

        const char *summary = (lvl == 0) ? "Circuito facil sin SWAT letal para practicar."
                          : (lvl == 1) ? "1 Servidor + 2 Camaras + 3 Patrullas."
                          : (lvl == 2) ? "2 Servidores + Laseres + Guardia Blindado."
                                       : "3 Servidores + 3 Laseres + 2 Blindados.";
        DrawText(summary, cx + 12, cy + 226, 11, LIGHTGRAY);
    }

    int bar_y = h - 52;
    DrawRectangle(36, bar_y, w - 72, 36, (Color){18, 25, 38, 255});
    DrawRectangleLines(36, bar_y, w - 72, 36, SKYBLUE);
    DrawText("[T] EXPEDIENTE DE AGENTES & SKINS   |   [ENTER] DESPLEGAR GOLPE SELECCIONADO   |   [F11] PANTALLA COMPLETA",
             50, bar_y + 11, 13, RAYWHITE);
}

static void draw_tutorial_screen(const WorldState *world, int w, int h) {
    float t = (float)GetTime();
    ClearBackground((Color){10, 13, 20, 255});

    DrawText("EXPEDIENTE DE ESPECIALISTAS, TACTICAS Y SKINS", 36, 22, 22, SKYBLUE);
    DrawText("[1-4] Seleccionar Agente   |   [C] o [Q] Cambiar Skin   |   [ENTER] o [ESC] Volver al Menu",
             36, 50, 13, GOLD);

    int idx = world->tutorial_agent_idx;
    if (idx < 0 || idx > 3) idx = 0;

    Color jacket, trim, head;
    const char *role_name, *skin_name, *desc;
    get_agent_palette((AgentRole)idx, world->agent_skins[idx], &jacket, &trim, &head, &role_name, &skin_name, &desc);

    for (int i = 0; i < 4; ++i) {
        int ty = 84 + i * 74;
        bool active = (i == idx);
        Color j2, tr2, h2;
        const char *rn2, *sn2, *d2;
        get_agent_palette((AgentRole)i, world->agent_skins[i], &j2, &tr2, &h2, &rn2, &sn2, &d2);

        DrawRectangle(36, ty, 250, 62, active ? (Color){24, 35, 52, 255} : (Color){16, 21, 32, 255});
        DrawRectangleLinesEx((Rectangle){36.0f, (float)ty, 250.0f, 62.0f}, active ? 2.0f : 1.0f,
                             active ? YELLOW : DARKGRAY);
        DrawText(rn2, 50, ty + 12, 13, active ? YELLOW : RAYWHITE);
        DrawText(TextFormat("Skin: %s", sn2), 50, ty + 32, 11, tr2);
    }

    int px = 304;
    int py = 84;
    int pw = w - px - 36;
    int ph = h - py - 68;
    if (pw < 300) pw = 300;
    if (ph < 280) ph = 280;

    DrawRectangle(px, py, pw, ph, (Color){15, 20, 30, 255});
    DrawRectangleLinesEx((Rectangle){(float)px, (float)py, (float)pw, (float)ph}, 1.5f, (Color){54, 68, 92, 255});

    DrawText(role_name, px + 20, py + 18, 20, trim);
    DrawText(TextFormat("SKIN ACTIVA: %s   [Pulsa C para alternar]", skin_name), px + 20, py + 44, 13, GOLD);
    DrawText(desc, px + 20, py + 70, 13, RAYWHITE);

    Rectangle stage = {(float)px + 20, (float)py + 102, 190.0f, 150.0f};
    DrawRectangleRec(stage, (Color){22, 28, 38, 255});
    DrawRectangleLinesEx(stage, 1.5f, trim);
    Vec2 demo_pos = {stage.x + stage.width * 0.5f, stage.y + stage.height * 0.55f};
    draw_humanoid_topdown(demo_pos, sinf(t * 1.3f) * 0.8f, t * 7.5f,
                          jacket, trim, head, idx + 1, true, 0.5f + 0.5f * sinf(t * 5.0f));
    DrawText("VISTA PREVIA EN VIVO", (int)stage.x + 12, (int)stage.y + (int)stage.height - 20, 10, LIGHTGRAY);

    int gx = px + 228;
    int gy = py + 102;
    DrawText("GUIA TACTICA DE OPERACION:", gx, gy, 13, SKYBLUE);
    DrawText("- [WASD] Mover especialista activo.", gx, gy + 24, 12, RAYWHITE);
    DrawText("- [E] Abrir/cerrar puertas y recoger botin.", gx, gy + 44, 12, RAYWHITE);
    DrawText("- [Q] Activar habilidad del rol elegido.", gx, gy + 64, 12, RAYWHITE);
    DrawText("- [F] Lanzar senuelo sonoro para distraer.", gx, gy + 84, 12, RAYWHITE);
    DrawText("- Hackea todos los SRV antes de taladrar.", gx, gy + 104, 12, GOLD);
    DrawText("- En Nivel 0 (Facil) practicas sin derrota.", gx, gy + 124, 12, GREEN);
}

static void draw_loading_screen(const WorldState *world, int w, int h) {
    float t = (float)GetTime();
    float progress = (world->loading_duration > 0.01f)
                         ? (world->loading_timer / world->loading_duration)
                         : 1.0f;
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    ClearBackground((Color){8, 10, 15, 255});

    int box_w = w - 120;
    if (box_w < 360) box_w = 360;
    int box_x = (w - box_w) / 2;

    DrawText("CARGANDO OPERACION...", box_x, 34, 24, SKYBLUE);
    DrawText(TextFormat("%s  |  %s", sim_level_title(world->selected_level),
                        sim_level_difficulty(world->selected_level)),
             box_x, 64, 14, GOLD);

    Rectangle art = {(float)box_x, 92.0f, (float)box_w, (float)(h - 196)};
    draw_heist_artwork(world->selected_level, art, t, true);

    int bar_y = h - 86;
    DrawRectangle(box_x, bar_y, box_w, 22, (Color){24, 30, 42, 255});
    DrawRectangle(box_x, bar_y, (int)((float)box_w * progress), 22, SKYBLUE);
    DrawRectangleLines(box_x, bar_y, box_w, 22, RAYWHITE);

    const char *status = (progress < 0.35f) ? "Descifrando planos y frecuencias de seguridad..."
                       : (progress < 0.75f) ? "Asignando especialistas y senuelos acusticos..."
                                            : "Enlace listo. Preparando plano tactico...";
    DrawText(status, box_x, bar_y + 28, 13, LIGHTGRAY);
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
                Color base = (world->level_id == 0)
                                 ? (((x + y) % 2 == 0) ? (Color){22, 32, 34, 255} : (Color){25, 36, 38, 255})
                           : (world->level_id >= 2)
                                 ? (((x + y) % 2 == 0) ? (Color){24, 25, 34, 255} : (Color){28, 29, 40, 255})
                                 : (((x + y) % 2 == 0) ? (Color){22, 27, 35, 255} : (Color){25, 30, 39, 255});
                DrawRectangle(px, py, sz, sz, base);
                DrawRectangleLines(px, py, sz, sz, (Color){32, 37, 48, 255});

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
                              g->armored ? 6 : 5, false, 0.0f);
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
        DrawRectangle((int)p.x - 10, (int)p.y - 5, 20, 12, (Color){185, 135, 20, 255});
        DrawRectangle((int)p.x - 8, (int)p.y - 8, 16, 10, GOLD);
        DrawRectangleLines((int)p.x - 8, (int)p.y - 8, 16, 10, YELLOW);
    }

    for (int i = 0; i < world->agent_count; ++i) {
        const Agent *a = &world->agents[i];
        if (a->extracted) continue;

        bool is_active = (i == (int)world->active_agent_idx) && (world->mode != SIM_PLANNING);
        Color jacket, trim, head;
        const char *rn, *sn, *ds;
        get_agent_palette(a->role, a->skin_id, &jacket, &trim, &head, &rn, &sn, &ds);

        draw_humanoid_topdown(a->pos, a->facing_angle, a->walk_cycle,
                              jacket, trim, head, i + 1, is_active, pulse);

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
        DrawText(sim_level_title(world->level_id), x, 14, 14, SKYBLUE);
        DrawText(TextFormat("OFFSHORE: $%d  |  [M] MENU", world->career_cash), x, 34, 11, GOLD);

        DrawText("1. ENFOQUE [1 / 2]", x, 58, 12, LIGHTGRAY);
        bool ghost = (world->approach == APPROACH_GHOST);
        DrawRectangle(x, 76, w, 66, ghost ? (Color){18, 56, 48, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 76.0f, (float)w, 66.0f}, ghost ? 2.0f : 1.0f, ghost ? GREEN : GRAY);
        DrawText("[1] SIGILO FANTASMA", x + 10, 84, 12, ghost ? GREEN : RAYWHITE);
        DrawText("+ 4 Senuelos | +25% Botin", x + 10, 103, 11, LIGHTGRAY);
        DrawText("- Alarma: SWAT en 32s", x + 10, 121, 11, (Color){240, 150, 150, 255});

        DrawRectangle(x, 148, w, 66, !ghost ? (Color){68, 38, 18, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 148.0f, (float)w, 66.0f}, !ghost ? 2.0f : 1.0f, !ghost ? ORANGE : GRAY);
        DrawText("[2] ASALTO COORDINADO", x + 10, 156, 12, !ghost ? ORANGE : RAYWHITE);
        DrawText("+ SWAT tarda 75s | Taladro rapido", x + 10, 175, 11, LIGHTGRAY);
        DrawText("- Patrullas mas rapidas", x + 10, 193, 11, (Color){240, 150, 150, 255});

        DrawText("2. ENTRADA [A / D]", x, 228, 12, LIGHTGRAY);
        bool west = (world->entry == ENTRY_WEST_ALLEY);
        DrawRectangle(x, 246, w, 52, west ? (Color){24, 42, 68, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 246.0f, (float)w, 52.0f}, west ? 2.0f : 1.0f, west ? SKYBLUE : GRAY);
        DrawText("[A] ACCESO OESTE (Seguro)", x + 10, 264, 12, west ? SKYBLUE : RAYWHITE);

        DrawRectangle(x, 304, w, 52, !west ? (Color){24, 42, 68, 255} : (Color){22, 27, 38, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 304.0f, (float)w, 52.0f}, !west ? 2.0f : 1.0f, !west ? SKYBLUE : GRAY);
        DrawText("[D] CONDUCTO SUR (Directo)", x + 10, 322, 12, !west ? SKYBLUE : RAYWHITE);

        DrawRectangle(x, 515, w, 50, (Color){24, 105, 62, 255});
        DrawRectangleLinesEx((Rectangle){(float)x, 515.0f, (float)w, 50.0f}, 2.0f, GREEN);
        DrawText("INICIAR GOLPE [ENTER]", x + 36, 532, 15, WHITE);
    } else {
        DrawText("OBJETIVOS TACTICOS", x, 12, 14, GOLD);
        bool step1 = sim_all_terminals_hacked(world);
        bool step2 = world->vault_opened;
        bool step3 = (world->total_cash > 0);

        DrawText(step1 ? "[OK] 1. Servidores (SRV)" : "[ ] 1. Hackear servidores", x, 36, 11, step1 ? GREEN : SKYBLUE);
        DrawText(step2 ? "[OK] 2. Boveda abierta" : "[ ] 2. Taladrar ([3] + [Q])", x, 54, 11, step2 ? GREEN : ORANGE);
        DrawText(step3 ? "[OK] 3. Botin asegurado" : "[ ] 3. Recoger botin ([E])", x, 72, 11, step3 ? GREEN : GOLD);
        DrawText("[ ] 4. Extraer en SALIDA", x, 90, 11, step3 ? GREEN : GRAY);

        DrawText("ESCUADRON [1 / 2 / 3 / 4]", x, 114, 12, LIGHTGRAY);

        for (int i = 0; i < world->agent_count; ++i) {
            int cy = 134 + i * 56;
            bool active = (i == (int)world->active_agent_idx);
            Color j2, tr2, h2;
            const char *rn2, *sn2, *d2;
            get_agent_palette(world->agents[i].role, world->agents[i].skin_id, &j2, &tr2, &h2, &rn2, &sn2, &d2);

            DrawRectangle(x, cy, w, 50, active ? (Color){26, 33, 46, 255} : (Color){19, 23, 32, 255});
            DrawRectangleLinesEx((Rectangle){(float)x, (float)cy, (float)w, 50.0f}, active ? 2.0f : 1.0f,
                                 active ? YELLOW : (Color){48, 56, 70, 255});

            DrawCircle(x + 15, cy + 16, 6.0f, tr2);
            DrawText(rn2, x + 28, cy + 9, 12, RAYWHITE);
            DrawText(sn2, x + 28, cy + 27, 10, LIGHTGRAY);

            if (world->agents[i].extracted) {
                DrawText("SALVO", x + w - 48, cy + 10, 10, GREEN);
            } else if (world->agents[i].ability_cooldown > 0.0f) {
                DrawText(TextFormat("%.1fs", world->agents[i].ability_cooldown), x + w - 40, cy + 10, 10, ORANGE);
            } else {
                DrawText("LISTO", x + w - 42, cy + 10, 10, GREEN);
            }
        }

        DrawRectangle(x, 366, w, 46, (Color){26, 30, 22, 255});
        DrawRectangleLines(x, 366, w, 46, GOLD);
        DrawText(TextFormat("BOTIN: $%d", world->total_cash), x + 10, 373, 14, GOLD);
        DrawText(TextFormat("OFFSHORE: $%d", world->career_cash), x + 10, 392, 11, LIGHTGRAY);

        DrawText("CONTROLES:", x, 424, 12, SKYBLUE);
        DrawText("[WASD] Mover | [1-4] Agente", x, 442, 11, LIGHTGRAY);
        DrawText("[E] Puerta/Oro | [Q] Habilidad", x, 460, 11, LIGHTGRAY);
        DrawText(TextFormat("[F] Senuelo (%d) | [SPACE] Pausa", world->decoys_left), x, 478, 11, YELLOW);
        DrawText("[R] Reiniciar | [M] Menu Principal", x, 496, 11, LIGHTGRAY);
    }
}

void ui_render(const WorldState *world) {
    ensure_textures_loaded();

    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    if (world->mode == SIM_MENU) {
        BeginDrawing();
        draw_main_menu(world, sw, sh);
        EndDrawing();
        return;
    }

    if (world->mode == SIM_TUTORIAL) {
        BeginDrawing();
        draw_tutorial_screen(world, sw, sh);
        EndDrawing();
        return;
    }

    if (world->mode == SIM_LOADING) {
        BeginDrawing();
        draw_loading_screen(world, sw, sh);
        EndDrawing();
        return;
    }

    const int map_w     = world->map.width * (int)TILE_SIZE;
    const int map_h     = world->map.height * (int)TILE_SIZE;
    const int virtual_w = map_w + PANEL_W;
    const int virtual_h = TOP_BAR_H + map_h + 12;

    float scale_x = (float)sw / (float)virtual_w;
    float scale_y = (float)sh / (float)virtual_h;
    float scale   = (scale_x < scale_y) ? scale_x : scale_y;

    Camera2D cam = {0};
    cam.target   = (Vector2){0.0f, 0.0f};
    cam.offset   = (Vector2){
        ((float)sw - (float)virtual_w * scale) * 0.5f,
        ((float)sh - (float)virtual_h * scale) * 0.5f
    };
    cam.rotation = 0.0f;
    cam.zoom     = scale;

    BeginDrawing();
    ClearBackground((Color){10, 12, 16, 255});
    BeginMode2D(cam);

    DrawRectangle(0, 0, map_w, TOP_BAR_H, (Color){14, 18, 26, 255});
    DrawText(world->radio_msg, 12, 11, 13, (world->heat == HEAT_LOCKDOWN) ? RED : SKYBLUE);

    if (world->level_id == 0) {
        DrawText("FACIL", map_w - 65, 11, 13, GREEN);
    } else if (world->mode == SIM_PLANNING) {
        DrawText(TextFormat("GOLPE %d", world->level_id), map_w - 82, 11, 13, YELLOW);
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
        DrawText(TextFormat("OPERACION COMPLETADA - RANGO [%c]", world->final_rank),
                 map_w / 2 - 220, map_h / 2 - 58, 24, GREEN);
        DrawText(TextFormat("Botin: $%d  |  Tiempo: %.1fs  |  Neutralizaciones: %d",
                            world->total_cash, (float)world->tick * FIXED_DT, world->takedowns_count),
                 map_w / 2 - 220, map_h / 2 - 22, 14, GOLD);
        DrawText("[N] Siguiente Golpe  |  [P] Replay  |  [R] Repetir  |  [M] Menu",
                 map_w / 2 - 225, map_h / 2 + 16, 14, RAYWHITE);
    } else if (world->mode == SIM_DEFEAT) {
        DrawRectangle(0, 0, map_w, map_h, (Color){44, 12, 14, 205});
        DrawText("GOLPE FALLIDO", map_w / 2 - 105, map_h / 2 - 24, 28, RED);
        DrawText("[P] Ver Replay | [R] Reintentar | [M] Menu", map_w / 2 - 145, map_h / 2 + 12, 15, RAYWHITE);
    }

    EndMode2D();

    BeginMode2D(cam);
    draw_side_panel(world, map_w, virtual_h);
    EndMode2D();

    EndDrawing();
}