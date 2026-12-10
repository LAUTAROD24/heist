#include "ui/render.h"
#include <math.h>
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PANEL_W 390
#define TOP_BAR_H 50
#define MAX_PARTICLES 256

typedef struct {
    Vec2  pos;
    Vec2  vel;
    float life;
    float max_life;
    float size;
    Color color;
    bool  additive;
} Particle;

static Particle particles[MAX_PARTICLES];
static float    screen_shake = 0.0f;
static uint32_t last_seen_tick = 0xFFFFFFFFu;
static SfxEvent last_fx_sfx = SFX_NONE;

static Texture2D menu_tex[4] = {0};
static Texture2D load_tex[4] = {0};
static bool textures_initialized = false;

static Font ui_font = {0};
static bool font_loaded = false;
static bool use_custom_font = false;

static float randf_range(float min_v, float max_v) {
    float r = (float)rand() / (float)RAND_MAX;
    return min_v + r * (max_v - min_v);
}

static void spawn_particles_burst(Vec2 pos, int count, float min_spd, float max_spd,
                                  float min_life, float max_life, float size,
                                  Color col, bool additive) {
    int spawned = 0;
    for (int i = 0; i < MAX_PARTICLES && spawned < count; ++i) {
        if (particles[i].life <= 0.0f) {
            float ang = randf_range(0.0f, 6.2831853f);
            float spd = randf_range(min_spd, max_spd);
            float lf  = randf_range(min_life, max_life);
            particles[i] = (Particle){
                .pos      = pos,
                .vel      = {cosf(ang) * spd, sinf(ang) * spd},
                .life     = lf,
                .max_life = lf,
                .size     = size,
                .color    = col,
                .additive = additive
            };
            spawned++;
        }
    }
}

static void update_and_trigger_fx(const WorldState *world, float dt) {
    if (screen_shake > 0.0f) {
        screen_shake -= 18.0f * dt;
        if (screen_shake < 0.0f) screen_shake = 0.0f;
    }

    for (int i = 0; i < MAX_PARTICLES; ++i) {
        if (particles[i].life > 0.0f) {
            particles[i].pos.x += particles[i].vel.x * dt;
            particles[i].pos.y += particles[i].vel.y * dt;
            particles[i].vel.x *= (1.0f - 3.2f * dt);
            particles[i].vel.y *= (1.0f - 3.2f * dt);
            particles[i].life  -= dt;
        }
    }

    if (world->mode != SIM_RUNNING && world->mode != SIM_REPLAY) return;

    /* Chispas continuas en el taladro si esta perforando */
    if (world->vault_drill > 0.01f && !world->vault_opened && (world->tick % 4u) == 0u) {
        Vec2 vpos = {18.5f * TILE_SIZE, 12.5f * TILE_SIZE};
        spawn_particles_burst(vpos, 3, 25.0f, 95.0f, 0.18f, 0.42f, 2.2f, ORANGE, true);
    }

    /* Destellos ambientales en el Diamante Imperial */
    if (world->level_id == 3 && !world->loot[0].collected && (world->tick % 12u) == 0u) {
        Vec2 dpos = {
            world->loot[0].pos.x + randf_range(-8.0f, 8.0f),
            world->loot[0].pos.y + randf_range(-8.0f, 8.0f)
        };
        spawn_particles_burst(dpos, 1, 6.0f, 18.0f, 0.35f, 0.70f, 2.0f, (Color){160, 245, 255, 255}, true);
    }

    /* Estela sutil de pasos del agente activo */
    const Agent *act = &world->agents[world->active_agent_idx];
    if (act->active && !act->extracted && (world->tick % 10u) == 0u) {
        spawn_particles_burst(act->pos, 1, 2.0f, 10.0f, 0.25f, 0.45f, 2.4f, (Color){120, 140, 170, 90}, false);
    }

    if (world->tick != last_seen_tick || world->last_sfx != last_fx_sfx) {
        last_seen_tick = world->tick;
        last_fx_sfx = world->last_sfx;

        if (world->last_sfx == SFX_DRILL) {
            Vec2 vpos = {18.5f * TILE_SIZE, 12.5f * TILE_SIZE};
            spawn_particles_burst(vpos, 26, 40.0f, 170.0f, 0.25f, 0.65f, 2.8f, GOLD, true);
            screen_shake = 6.5f;
        } else if (world->last_sfx == SFX_EMP) {
            spawn_particles_burst(act->pos, 34, 60.0f, 220.0f, 0.30f, 0.75f, 3.0f, SKYBLUE, true);
            screen_shake = 4.5f;
        } else if (world->last_sfx == SFX_DECOY) {
            spawn_particles_burst(act->pos, 20, 18.0f, 65.0f, 0.65f, 1.35f, 6.0f, (Color){180, 190, 205, 130}, false);
        } else if (world->last_sfx == SFX_TAKEDOWN) {
            spawn_particles_burst(act->pos, 14, 30.0f, 110.0f, 0.20f, 0.45f, 2.6f, WHITE, true);
            screen_shake = 4.0f;
        } else if (world->last_sfx == SFX_LOOT) {
            spawn_particles_burst(act->pos, 22, 35.0f, 130.0f, 0.35f, 0.80f, 3.0f, GOLD, true);
        } else if (world->last_sfx == SFX_ALARM) {
            screen_shake = 9.0f;
        }
    }
}

static void draw_particles(void) {
    for (int i = 0; i < MAX_PARTICLES; ++i) {
        const Particle *p = &particles[i];
        if (p->life <= 0.0f || p->additive) continue;
        float ratio = p->life / p->max_life;
        Color c = p->color;
        c.a = (unsigned char)((float)c.a * ratio);
        DrawCircleV((Vector2){p->pos.x, p->pos.y}, p->size * (0.5f + 0.5f * ratio), c);
    }

    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_PARTICLES; ++i) {
        const Particle *p = &particles[i];
        if (p->life <= 0.0f || !p->additive) continue;
        float ratio = p->life / p->max_life;
        Color c = p->color;
        c.a = (unsigned char)(235.0f * ratio);
        Vector2 vpos = {p->pos.x, p->pos.y};
        DrawCircleV(vpos, p->size * ratio, c);
        DrawCircleV(vpos, p->size * ratio * 1.9f, (Color){c.r, c.g, c.b, (unsigned char)(c.a / 3)});
    }
    EndBlendMode();
}

static Color color_with_alpha(Color c, unsigned char a) {
    c.a = a;
    return c;
}

static float ui_scale_px(float base_at_1080p) {
    int sh = GetScreenHeight();
    if (sh <= 0) sh = 1080;
    float s = base_at_1080p * ((float)sh / 1080.0f);
    if (s < 16.0f) s = 16.0f;
    return s;
}

static void ensure_font_loaded(void) {
    if (font_loaded) return;

    int codepoints[224];
    for (int i = 0; i < 224; ++i) {
        codepoints[i] = 32 + i;
    }

    const char *font_candidates[] = {
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/segoeuib.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/consola.ttf"
    };

    int count = (int)(sizeof(font_candidates) / sizeof(font_candidates[0]));
    for (int i = 0; i < count; ++i) {
        if (FileExists(font_candidates[i])) {
            Font f = LoadFontEx(font_candidates[i], 64, codepoints, 224);
            if (f.texture.id != 0) {
                SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
                ui_font = f;
                use_custom_font = true;
                break;
            }
        }
    }

    if (!use_custom_font) {
        ui_font = GetFontDefault();
    }
    font_loaded = true;
}

static float ui_measure_text(const char *text, float font_size) {
    ensure_font_loaded();
    if (text == NULL) return 0.0f;
    if (use_custom_font) {
        return MeasureTextEx(ui_font, text, font_size, 1.0f).x;
    }
    return (float)MeasureText(text, (int)font_size);
}

static void ui_draw_text(const char *text, float x, float y, float font_size, Color col) {
    ensure_font_loaded();
    if (text == NULL) return;
    if (use_custom_font) {
        DrawTextEx(ui_font, text, (Vector2){x, y}, font_size, 1.0f, col);
    } else {
        DrawText(text, (int)x, (int)y, (int)font_size, col);
    }
}

static Texture2D load_texture_with_fallback(const char *primary_path, const char *fallback_path) {
    if (primary_path != NULL && FileExists(primary_path)) {
        Texture2D t = LoadTexture(primary_path);
        if (t.id != 0) {
            SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
            return t;
        }
    }
    if (fallback_path != NULL && FileExists(fallback_path)) {
        Texture2D t = LoadTexture(fallback_path);
        if (t.id != 0) {
            SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
            return t;
        }
    }
    Texture2D empty = {0};
    return empty;
}

static void ensure_textures_loaded(void) {
    ensure_font_loaded();
    if (textures_initialized) return;

    const char *menu_png[4] = {
        "assets/menu/level_0.png",
        "assets/menu/level_1.png",
        "assets/menu/level_2.png",
        "assets/menu/level_3.png"
    };
    const char *menu_jpg[4] = {
        "assets/menu/level_0.jpg",
        "assets/menu/level_1.jpg",
        "assets/menu/level_2.jpg",
        "assets/menu/level_3.jpg"
    };
    const char *load_png[4] = {
        "assets/loading/load_0.png",
        "assets/loading/load_1.png",
        "assets/loading/load_2.png",
        "assets/loading/load_3.png"
    };
    const char *load_jpg[4] = {
        "assets/loading/load_0.jpg",
        "assets/loading/load_1.jpg",
        "assets/loading/load_2.jpg",
        "assets/loading/load_3.jpg"
    };

    for (int i = 0; i < 4; ++i) {
        menu_tex[i] = load_texture_with_fallback(menu_png[i], menu_jpg[i]);
        load_tex[i] = load_texture_with_fallback(load_png[i], load_jpg[i]);
    }
    textures_initialized = true;
}

void ui_unload_textures(void) {
    if (textures_initialized) {
        for (int i = 0; i < 4; ++i) {
            if (menu_tex[i].id != 0) {
                UnloadTexture(menu_tex[i]);
                menu_tex[i] = (Texture2D){0};
            }
            if (load_tex[i].id != 0) {
                UnloadTexture(load_tex[i]);
                load_tex[i] = (Texture2D){0};
            }
        }
        textures_initialized = false;
    }

    if (font_loaded && use_custom_font && ui_font.texture.id != 0) {
        UnloadFont(ui_font);
        ui_font = (Font){0};
        use_custom_font = false;
        font_loaded = false;
    }
}

static const char *get_heist_description(int level_id) {
    if (level_id == 0) {
        return "Entrenamiento sin SWAT letal. Practica sigilo, hackeo de servidores y rotacion.";
    }
    if (level_id == 1) {
        return "1 Servidor + 2 Camaras + 3 Patrullas. Lingotes pesados y efectivo en boveda.";
    }
    if (level_id == 2) {
        return "2 Servidores + Laseres + Blindado + Obra de Arte en galeria exterior.";
    }
    return "3 Servidores + 3 Laseres + 2 Blindados + DIAMANTE IMPERIAL en vitrina.";
}

static void draw_wrapped_text(const char *text, float x, float y, float max_w, float font_size, float line_h, Color col) {
    if (text == NULL || max_w <= 24.0f) return;

    char buf[512];
    snprintf(buf, sizeof(buf), "%s", text);

    char line[512] = {0};
    char candidate[512] = {0};
    float cur_y = y;

    char *token = strtok(buf, " ");
    while (token != NULL) {
        if (line[0] == '\0') {
            snprintf(candidate, sizeof(candidate), "%s", token);
        } else {
            snprintf(candidate, sizeof(candidate), "%s %s", line, token);
        }

        if (ui_measure_text(candidate, font_size) > max_w && line[0] != '\0') {
            ui_draw_text(line, x, cur_y, font_size, col);
            cur_y += line_h;
            snprintf(line, sizeof(line), "%s", token);
        } else {
            snprintf(line, sizeof(line), "%s", candidate);
        }
        token = strtok(NULL, " ");
    }

    if (line[0] != '\0') {
        ui_draw_text(line, x, cur_y, font_size, col);
    }
}

static bool draw_ui_button_ex(Rectangle rect, const char *label, float font_size,
                              Color base_bg, Color hover_bg, Color border_col, Color text_col,
                              Vector2 mouse, bool clicked_frame) {
    bool hovered = CheckCollisionPointRec(mouse, rect);
    bool clicked = hovered && clicked_frame;

    DrawRectangleRec(rect, hovered ? hover_bg : base_bg);
    DrawRectangleLinesEx(rect, hovered ? 2.5f : 1.6f, hovered ? GOLD : border_col);

    float tw = ui_measure_text(label, font_size);
    float tx = rect.x + (rect.width - tw) * 0.5f;
    float ty = rect.y + (rect.height - font_size) * 0.5f;
    ui_draw_text(label, tx, ty, font_size, text_col);

    return clicked;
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
        *desc      = "Hackeo 1.65x veloz, EMP [Q] y desactiva vitrinas laser con [E]/[Q].";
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
        *desc      = "Emisor holosonico [Q] gratis y carga lingotes pesados sin perder velocidad.";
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
    const int ray_count = 48;
    Vector2 origin = {pos.x, pos.y};
    float start_angle = facing - fov * 0.5f;
    float step_angle  = fov / (float)ray_count;

    Vector2 prev_pt = cast_vision_ray(map, pos, start_angle, range);
    Color edge_col  = color_with_alpha(cone_color, (unsigned char)(cone_color.a + 45));

    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 1; i <= ray_count; ++i) {
        float a = start_angle + step_angle * (float)i;
        Vector2 cur_pt = cast_vision_ray(map, pos, a, range);
        DrawTriangle(origin, cur_pt, prev_pt, cone_color);
        DrawLineV(prev_pt, cur_pt, edge_col);
        prev_pt = cur_pt;
    }
    EndBlendMode();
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
DrawCircleGradient((Vector2){pos.x, pos.y}, 24.0f + 3.0f * pulse,
                   (Color){trim_col.r, trim_col.g, trim_col.b, 85}, (Color){0, 0, 0, 0});
        EndBlendMode();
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
        DrawCircleV(lamp, 2.4f, (Color){255, 245, 190, 255});
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient(lamp, 12.0f, (Color){255, 240, 175, 120}, (Color){0, 0, 0, 0});
        EndBlendMode();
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
    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0 || box.width <= 1.0f || box.height <= 1.0f) return;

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
        DrawRectangleLinesEx(box, 1.5f, (Color){95, 118, 152, 230});
        return;
    }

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

static void draw_main_menu(WorldState *world, int w, int h) {
    float t = (float)GetTime();
    Vector2 mouse = GetMousePosition();
    bool mouse_clicked = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    ClearBackground((Color){9, 13, 21, 255});

    float f_title = ui_scale_px(44.0f);
    float f_sub   = ui_scale_px(25.0f);
    float f_h_lvl = ui_scale_px(32.0f);
    float f_meta  = ui_scale_px(24.0f);
    float f_body  = ui_scale_px(23.0f);
    float f_btn   = ui_scale_px(23.0f);
    float f_bar   = ui_scale_px(22.0f);

    for (int gx = 0; gx < w; gx += 48) {
        DrawLine(gx, 0, gx, h, (Color){22, 30, 44, 110});
    }
    for (int gy = 0; gy < h; gy += 48) {
        DrawLine(0, gy, w, gy, (Color){22, 30, 44, 110});
    }

    int hdr_h = (int)(f_title + f_sub + 34.0f);
    if (hdr_h < 94) hdr_h = 94;

    DrawRectangle(0, 0, w, hdr_h, (Color){13, 18, 28, 245});
    DrawLine(0, hdr_h, w, hdr_h, (Color){42, 56, 78, 255});
    ui_draw_text("HEIST", 32.0f, 10.0f, f_title, RAYWHITE);
    ui_draw_text(TextFormat("OFFSHORE: $%d   |   SELECCIONADO: [%d] %s",
                            world->career_cash, world->selected_level, sim_level_title(world->selected_level)),
                 32.0f, 14.0f + f_title, f_sub, GOLD);

    float top_btn_w = ui_measure_text("MERCADO & AGENTES [T]", f_btn) + 42.0f;
    float top_btn_h = f_btn + 22.0f;
    if (draw_ui_button_ex((Rectangle){(float)w - top_btn_w - 32.0f, ((float)hdr_h - top_btn_h) * 0.5f, top_btn_w, top_btn_h},
                          "MERCADO & AGENTES [T]", f_btn,
                          (Color){22, 32, 48, 255}, (Color){34, 52, 78, 255}, SKYBLUE, SKYBLUE,
                          mouse, mouse_clicked)) {
        world->mode = SIM_TUTORIAL;
    }

    int bar_h = (int)(f_bar + 22.0f);
    if (bar_h < 46) bar_h = 46;
    int gap = 16;
    int grid_x = 32;
    int grid_y = hdr_h + 12;
    int grid_w = w - 64;
    int grid_h = h - grid_y - bar_h - 20;
    if (grid_w < 360) grid_w = 360;
    if (grid_h < 280) grid_h = 280;

    int cell_w = (grid_w - gap) / 2;
    int cell_h = (grid_h - gap) / 2;

    for (int lvl = 0; lvl < 4; ++lvl) {
        int col = lvl % 2;
        int row = lvl / 2;
        float qx = (float)(grid_x + col * (cell_w + gap));
        float qy = (float)(grid_y + row * (cell_h + gap));
        Rectangle cell_rect = {qx, qy, (float)cell_w, (float)cell_h};

        bool hovered = CheckCollisionPointRec(mouse, cell_rect);
        bool selected = (world->selected_level == lvl);

        int info_w = (int)((float)cell_w * 0.54f);
        if (info_w < 290) info_w = 290;
        if (info_w > cell_w - 104) info_w = cell_w - 104;
        int img_w = cell_w - info_w - 28;
        if (img_w < 92) img_w = 92;

        float tx = qx + 20.0f + (float)img_w;
        float ty = qy + 14.0f;
        float tw = (qx + (float)cell_w) - tx - 14.0f;
        float btn_h = f_btn + 18.0f;
        float btn_y = qy + (float)cell_h - btn_h - 12.0f;
        Rectangle sel_btn = {tx, btn_y, tw, btn_h};

        bool btn_clicked = CheckCollisionPointRec(mouse, sel_btn) && mouse_clicked;

        if (btn_clicked) {
            world->selected_level = (uint8_t)lvl;
            world->loading_timer = 0.0f;
            world->mode = SIM_LOADING;
        } else if (hovered && mouse_clicked) {
            if (world->selected_level == lvl) {
                world->loading_timer = 0.0f;
                world->mode = SIM_LOADING;
            } else {
                world->selected_level = (uint8_t)lvl;
            }
        }

        selected = (world->selected_level == lvl);
        Color bg = selected ? (Color){22, 35, 54, 255}
                 : hovered  ? (Color){19, 28, 42, 250}
                            : (Color){14, 19, 29, 245};
        Color border = selected ? GOLD : (hovered ? SKYBLUE : (Color){52, 66, 88, 255});

        DrawRectangleRec(cell_rect, bg);
        DrawRectangleLinesEx(cell_rect, selected ? 2.8f : (hovered ? 2.2f : 1.5f), border);

        Rectangle img_box = {qx + 12.0f, qy + 12.0f, (float)img_w, (float)cell_h - 24.0f};
        draw_heist_artwork(lvl, img_box, t, false);

        ui_draw_text(TextFormat("[%d] %s", lvl, sim_level_title(lvl)), tx, ty, f_h_lvl,
                     selected ? GOLD : (hovered ? SKYBLUE : RAYWHITE));

        Color diff_col = (lvl == 0) ? GREEN : ((lvl == 3) ? RED : ORANGE);
        float y2 = ty + f_h_lvl + 8.0f;
        float y3 = y2 + f_meta + 6.0f;
        float y4 = y3 + f_meta + 10.0f;

        ui_draw_text(sim_level_difficulty(lvl), tx, y2, f_meta, diff_col);
        ui_draw_text(TextFormat("BOTIN BASE: $%d", sim_level_payout(lvl)), tx, y3, f_meta, GOLD);
        draw_wrapped_text(get_heist_description(lvl), tx, y4, tw, f_body, f_body + 6.0f, LIGHTGRAY);

        if (btn_y > y4 + 34.0f) {
            draw_ui_button_ex(sel_btn,
                              selected ? "DESPLEGAR GOLPE" : "ELEGIR GOLPE",
                              f_btn,
                              selected ? (Color){24, 96, 58, 255} : (Color){24, 34, 50, 255},
                              selected ? (Color){32, 126, 76, 255} : (Color){36, 54, 78, 255},
                              selected ? GREEN : SKYBLUE,
                              RAYWHITE,
                              mouse, false);
        }
    }

    float bar_y = (float)(h - bar_h - 8);
    DrawRectangle(32, (int)bar_y, w - 64, bar_h, (Color){16, 22, 34, 255});
    DrawRectangleLines(32, (int)bar_y, w - 64, bar_h, (Color){52, 68, 92, 255});
    ui_draw_text("Clic en tarjeta para elegir (segundo clic o boton para iniciar)  |  [T] Mercado Offshore  |  [ENTER] Iniciar  |  [F11] Pantalla Completa",
                 44.0f, bar_y + ((float)bar_h - f_bar) * 0.5f, f_bar, LIGHTGRAY);
}

static void draw_tutorial_screen(WorldState *world, int w, int h) {
    float t = (float)GetTime();
    Vector2 mouse = GetMousePosition();
    bool mouse_clicked = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    ClearBackground((Color){10, 13, 20, 255});

    float f_title = ui_scale_px(32.0f);
    float f_sub   = ui_scale_px(20.0f);
    float f_body  = ui_scale_px(19.0f);

    ui_draw_text("GHOSTLINE // MERCADO NEGRO OFFSHORE & ESPECIALISTAS", 32.0f, 16.0f, f_title, SKYBLUE);
    ui_draw_text(TextFormat("FONDOS OFFSHORE DISPONIBLES: $%d   |   [1-4] Agente   |   [C] Skin", world->career_cash),
                 32.0f, 22.0f + f_title, f_sub, GOLD);

    float btn_w = ui_measure_text("VOLVER AL MENU", f_sub) + 34.0f;
    float btn_h = f_sub + 18.0f;
    if (draw_ui_button_ex((Rectangle){(float)w - btn_w - 32.0f, 18.0f, btn_w, btn_h},
                          "VOLVER AL MENU", f_sub,
                          (Color){24, 32, 46, 255}, (Color){38, 52, 74, 255}, SKYBLUE, RAYWHITE,
                          mouse, mouse_clicked)) {
        world->mode = SIM_MENU;
    }

    int idx = world->tutorial_agent_idx;
    if (idx < 0 || idx > 3) idx = 0;

    Color jacket, trim, head;
    const char *role_name, *skin_name, *desc;
    get_agent_palette((AgentRole)idx, world->agent_skins[idx], &jacket, &trim, &head, &role_name, &skin_name, &desc);

    int list_top = (int)(32.0f + f_title + f_sub + 18.0f);
    int tab_h = (h - list_top - 48) / 4;
    if (tab_h < 68) tab_h = 68;
    if (tab_h > 105) tab_h = 105;

    for (int i = 0; i < 4; ++i) {
        int ty = list_top + i * (tab_h + 10);
        bool active = (i == idx);
        Color j2, tr2, h2;
        const char *rn2, *sn2, *d2;
        get_agent_palette((AgentRole)i, world->agent_skins[i], &j2, &tr2, &h2, &rn2, &sn2, &d2);

        Rectangle tab = {32.0f, (float)ty, 310.0f, (float)tab_h};
        if (CheckCollisionPointRec(mouse, tab) && mouse_clicked) {
            world->tutorial_agent_idx = (uint8_t)i;
        }

        DrawRectangleRec(tab, active ? (Color){24, 35, 52, 255} : (Color){16, 21, 32, 255});
        DrawRectangleLinesEx(tab, active ? 2.2f : 1.2f, active ? YELLOW : DARKGRAY);
        ui_draw_text(rn2, 46.0f, (float)(ty + 10), f_sub, active ? YELLOW : RAYWHITE);
        ui_draw_text(TextFormat("Skin: %s", sn2), 46.0f, (float)(ty + 14) + f_sub, f_body, tr2);
    }

    int px = 360;
    int py = list_top;
    int pw = w - px - 32;
    int ph = h - py - 38;
    if (pw < 300) pw = 300;
    if (ph < 280) ph = 280;

    DrawRectangle(px, py, pw, ph, (Color){15, 20, 30, 255});
    DrawRectangleLinesEx((Rectangle){(float)px, (float)py, (float)pw, (float)ph}, 1.5f, (Color){54, 68, 92, 255});

    ui_draw_text(role_name, (float)(px + 22), (float)(py + 16), ui_scale_px(28.0f), trim);
    ui_draw_text(TextFormat("SKIN ACTIVA: %s   [Pulsa C para alternar]", skin_name),
                 (float)(px + 22), (float)(py + 52), f_body, GOLD);
    draw_wrapped_text(desc, (float)(px + 22), (float)(py + 78), (float)(pw - 44), f_body, f_body + 5.0f, RAYWHITE);

    float sec_y = (float)(py + 128);
    Rectangle stage = {(float)px + 22.0f, sec_y, 210.0f, 165.0f};
    DrawRectangleRec(stage, (Color){22, 28, 38, 255});
    DrawRectangleLinesEx(stage, 1.5f, trim);
    Vec2 demo_pos = {stage.x + stage.width * 0.5f, stage.y + stage.height * 0.55f};
    draw_humanoid_topdown(demo_pos, sinf(t * 1.3f) * 0.8f, t * 7.5f,
                          jacket, trim, head, idx + 1, true, 0.5f + 0.5f * sinf(t * 5.0f));
    ui_draw_text("VISTA PREVIA EN VIVO", stage.x + 12.0f, stage.y + stage.height - 24.0f, 14.0f, LIGHTGRAY);

    float gx = (float)(px + 252);
    float gy = sec_y;
    float shop_w = (float)(pw - 274);
    ui_draw_text("MEJORAS PERMANENTES DEL ESCUADRON (CLICK PARA COMPRAR):", gx, gy, f_sub, SKYBLUE);

    const char *upg_names[UPGRADE_COUNT] = {
        "Taladro de Plasma (+45% vel.)",
        "Bateria EMP Extendida (22s)",
        "Bolsa Tactica (+2 Senuelos)",
        "Botas Silenciosas (+12% vel.)"
    };

    for (int u = 0; u < UPGRADE_COUNT; ++u) {
        float uy = gy + 32.0f + (float)u * 48.0f;
        Rectangle u_rect = {gx, uy, shop_w, 40.0f};
        bool owned = world->upgrades[u];
        int cost = sim_upgrade_cost((UpgradeId)u);
        bool can_afford = (world->career_cash >= cost);

        const char *btn_lbl = owned
                                  ? TextFormat("[ADQUIRIDO] %s", upg_names[u])
                                  : TextFormat("%s  -  $%d", upg_names[u], cost);

        if (draw_ui_button_ex(u_rect, btn_lbl, f_body,
                              owned ? (Color){20, 68, 44, 255} : (can_afford ? (Color){24, 38, 58, 255} : (Color){24, 24, 30, 255}),
                              owned ? (Color){20, 68, 44, 255} : (can_afford ? (Color){36, 58, 86, 255} : (Color){24, 24, 30, 255}),
                              owned ? GREEN : (can_afford ? GOLD : DARKGRAY),
                              owned ? GREEN : (can_afford ? RAYWHITE : GRAY),
                              mouse, mouse_clicked)) {
            sim_buy_upgrade(world, (UpgradeId)u);
        }
    }

    float tip_y = sec_y + 235.0f;
    ui_draw_text("NUEVOS CONTROLES:  [X] Ordenar al escuadron seguir/mantener  |  [E] Robar obras, oro y Diamante Imperial",
                 (float)(px + 22), tip_y, f_body, GOLD);
}

static void draw_loading_screen(const WorldState *world, int w, int h) {
    float t = (float)GetTime();
    float progress = (world->loading_duration > 0.01f)
                         ? (world->loading_timer / world->loading_duration)
                         : 1.0f;
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    int lvl = world->selected_level;
    if (lvl < 0 || lvl > 3) lvl = 1;

    float f_title = ui_scale_px(32.0f);
    float f_meta  = ui_scale_px(21.0f);
    float f_body  = ui_scale_px(19.0f);

    ClearBackground((Color){8, 10, 15, 255});

    int box_w = w - 100;
    if (box_w < 360) box_w = 360;
    int box_x = (w - box_w) / 2;

    ui_draw_text("GHOSTLINE // CARGANDO OPERACION...", (float)box_x, 18.0f, f_title, SKYBLUE);
    ui_draw_text(TextFormat("[%d] %s  |  %s  |  BOTIN BASE: $%d",
                            lvl, sim_level_title(lvl), sim_level_difficulty(lvl), sim_level_payout(lvl)),
                 (float)box_x, 22.0f + f_title, f_meta, GOLD);
    draw_wrapped_text(get_heist_description(lvl), (float)box_x, 28.0f + f_title + f_meta,
                      (float)box_w, f_body, f_body + 4.0f, LIGHTGRAY);

    float art_y = 60.0f + f_title + f_meta + f_body;
    float art_h = (float)h - art_y - 96.0f;
    if (art_h < 120.0f) art_h = 120.0f;

    Rectangle art = {(float)box_x, art_y, (float)box_w, art_h};
    draw_heist_artwork(lvl, art, t, true);

    int bar_y = h - 78;
    DrawRectangle(box_x, bar_y, box_w, 26, (Color){24, 30, 42, 255});
    DrawRectangle(box_x, bar_y, (int)((float)box_w * progress), 26, SKYBLUE);
    DrawRectangleLines(box_x, bar_y, box_w, 26, RAYWHITE);

    const char *status = (progress < 0.35f) ? "Descifrando planos y frecuencias de seguridad..."
                       : (progress < 0.75f) ? "Asignando especialistas y senuelos acusticos..."
                                            : "Enlace listo. Preparando plano tactico...";
    ui_draw_text(status, (float)box_x, (float)(bar_y + 30), f_body, LIGHTGRAY);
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
            Vec2 tile_center = {(float)px + TILE_SIZE * 0.5f, (float)py + TILE_SIZE * 0.5f};
            bool visible = (world->mode == SIM_PLANNING) || sim_is_point_visible_to_squad(world, tile_center);

            if (t == TILE_EXTRACTION) {
                unsigned char glow = (unsigned char)(140 + (int)(95.0f * pulse));
                DrawRectangle(px, py, sz, sz, (Color){18, 68, 44, 255});
                DrawRectangleLinesEx((Rectangle){(float)px + 2, (float)py + 2, (float)sz - 4, (float)sz - 4},
                                     2.0f, (Color){70, 240, 150, glow});
                ui_draw_text("SALIDA", (float)(px + 2), (float)(py + 12), 11.0f, (Color){160, 255, 200, glow});
            } else if (t != TILE_WALL) {
                Color base = (world->level_id == 0)
                                 ? (((x + y) % 2 == 0) ? (Color){22, 32, 34, 255} : (Color){25, 36, 38, 255})
                           : (world->level_id == 2)
                                 ? (((x + y) % 2 == 0) ? (Color){26, 25, 30, 255} : (Color){30, 29, 36, 255})
                           : (world->level_id == 3)
                                 ? (((x + y) % 2 == 0) ? (Color){26, 22, 36, 255} : (Color){31, 26, 42, 255})
                                 : (((x + y) % 2 == 0) ? (Color){22, 27, 35, 255} : (Color){25, 30, 39, 255});
                DrawRectangle(px, py, sz, sz, base);
                DrawRectangleLines(px, py, sz, sz, (Color){32, 37, 48, 255});

                if (y > 0 && map->tiles[y - 1][x] == TILE_WALL) {
                    DrawRectangle(px, py, sz, 8, (Color){8, 10, 14, 150});
                }
                if (x > 0 && map->tiles[y][x - 1] == TILE_WALL) {
                    DrawRectangle(px, py, 6, sz, (Color){8, 10, 14, 115});
                }
                if (!visible) {
                    DrawRectangle(px, py, sz, sz, (Color){5, 7, 12, 160});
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
        Vec2 mid = {(s.x + e.x) * 0.5f, (s.y + e.y) * 0.5f};
        if (world->mode == SIM_RUNNING && !sim_is_point_visible_to_squad(world, mid) &&
            !sim_is_point_visible_to_squad(world, ls->start) && !sim_is_point_visible_to_squad(world, ls->end)) {
            continue;
        }
        DrawCircleV(s, 4.0f, DARKGRAY);
        DrawCircleV(e, 4.0f, DARKGRAY);
        if (ls->disabled_timer > 0.0f) {
            DrawLineEx(s, e, 1.5f, (Color){90, 170, 230, 90});
        } else if (ls->active) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawLineEx(s, e, 8.0f, (Color){255, 45, 65, 85});
            DrawLineEx(s, e, 2.2f, (Color){255, 130, 145, 255});
            EndBlendMode();
        } else {
            DrawLineEx(s, e, 1.0f, (Color){255, 70, 90, 45});
        }
    }

    for (int c = 0; c < world->camera_count; ++c) {
        const SecurityCamera *cam = &world->cameras[c];
        if (world->mode == SIM_RUNNING && !sim_is_point_visible_to_squad(world, cam->pos)) continue;

        if (cam->disabled_timer <= 0.0f) {
            Color c_col = cam->alerting ? (Color){255, 50, 50, 72} : (Color){180, 120, 255, 34};
            draw_vision_cone(&world->map, cam->pos, cam->current_angle, cam->vision_fov, cam->vision_range, c_col);
        }
        Color body = (cam->disabled_timer > 0.0f) ? DARKGRAY : (cam->alerting ? RED : (Color){52, 60, 78, 255});
        DrawCircleV((Vector2){cam->pos.x, cam->pos.y}, 7.0f, body);
        DrawCircleLines((int)cam->pos.x, (int)cam->pos.y, 7.0f, WHITE);
        Vector2 lens = {cam->pos.x + cosf(cam->current_angle) * 6.0f, cam->pos.y + sinf(cam->current_angle) * 6.0f};
        DrawCircleV(lens, 2.5f, (cam->disabled_timer > 0.0f) ? GRAY : (cam->alerting ? RED : VIOLET));
        if (cam->disabled_timer > 0.0f) {
            ui_draw_text("EMP", cam->pos.x - 10.0f, cam->pos.y - 19.0f, 11.0f, SKYBLUE);
        }
    }

    for (int i = 0; i < world->guard_count; ++i) {
        const Guard *g = &world->guards[i];
        if (world->mode == SIM_RUNNING && !sim_is_point_visible_to_squad(world, g->pos)) continue;

        if (g->state == GUARD_UNCONSCIOUS) {
            float c = cosf(g->facing_angle), s = sinf(g->facing_angle);
            Vector2 p1 = {g->pos.x - c * 11.0f, g->pos.y - s * 11.0f};
            Vector2 p2 = {g->pos.x + c * 11.0f, g->pos.y + s * 11.0f};
            DrawLineEx(p1, p2, 9.0f, (Color){36, 54, 86, 210});
            DrawCircleV(p2, 4.8f, (Color){165, 145, 130, 210});
            ui_draw_text("ZZZ", g->pos.x - 10.0f, g->pos.y - 19.0f, 11.0f, SKYBLUE);
            continue;
        }

        Color cone_color   = (Color){90, 195, 255, 38};
        Color jacket_color = g->armored ? (Color){125, 34, 46, 255} : (Color){32, 78, 148, 255};
        Color trim_color   = g->armored ? (Color){175, 52, 68, 255} : (Color){52, 114, 195, 255};
        Color head_color   = g->armored ? (Color){44, 48, 58, 255}  : (Color){26, 46, 84, 255};

        if (g->state == GUARD_SUSPICIOUS) {
            cone_color = (Color){245, 195, 50, 58};
        } else if (g->state == GUARD_ALERT) {
            cone_color = (Color){245, 55, 55, 75};
        }

        draw_vision_cone(&world->map, g->pos, g->facing_angle, g->vision_fov, g->vision_range, cone_color);
        draw_humanoid_topdown(g->pos, g->facing_angle, g->walk_cycle,
                              jacket_color, trim_color, head_color,
                              g->armored ? 6 : 5, false, 0.0f);
    }
}

static void draw_loot_item(const LootBag *item, float pulse) {
    Vec2 p = item->pos;

    if (item->type == LOOT_IMPERIAL_DIAMOND) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient((Vector2){p.x, p.y}, 34.0f + 6.0f * pulse,
                            (Color){90, 225, 255, 115}, (Color){0, 0, 0, 0});
        EndBlendMode();

        Vector2 top   = {p.x, p.y - 11.0f};
        Vector2 right = {p.x + 10.0f, p.y};
        Vector2 bot   = {p.x, p.y + 11.0f};
        Vector2 left  = {p.x - 10.0f, p.y};

        DrawTriangle(top, left, right, (Color){110, 235, 255, 255});
        DrawTriangle(bot, right, left, (Color){45, 175, 235, 255});
        DrawLineV(top, right, WHITE);
        DrawLineV(right, bot, SKYBLUE);
        DrawLineV(bot, left, SKYBLUE);
        DrawLineV(left, top, WHITE);
        DrawCircleLines((int)p.x, (int)p.y, 13.0f + 3.0f * pulse, (Color){150, 245, 255, 200});

        if (item->glass_cased) {
            DrawRectangleLinesEx((Rectangle){p.x - 14.0f, p.y - 14.0f, 28.0f, 28.0f}, 2.0f, RED);
            ui_draw_text("VITRINA", p.x - 22.0f, p.y - 26.0f, 10.0f, RED);
        } else {
            ui_draw_text("DIAMANTE", p.x - 25.0f, p.y - 25.0f, 10.0f, SKYBLUE);
        }
    } else if (item->type == LOOT_PAINTING) {
        DrawRectangle((int)p.x - 11, (int)p.y - 9, 22, 18, (Color){165, 118, 36, 255});
        DrawRectangle((int)p.x - 8, (int)p.y - 6, 16, 12, (Color){48, 92, 145, 255});
        DrawCircle((int)p.x - 2, (int)p.y - 1, 3.0f, GOLD);
        DrawRectangleLines((int)p.x - 11, (int)p.y - 9, 22, 18, GOLD);
    } else if (item->type == LOOT_CASH_PACK) {
        DrawRectangle((int)p.x - 10, (int)p.y - 6, 20, 12, (Color){38, 128, 68, 255});
        DrawRectangleLines((int)p.x - 10, (int)p.y - 6, 20, 12, (Color){125, 245, 155, 255});
        DrawRectangle((int)p.x - 3, (int)p.y - 6, 6, 12, (Color){225, 235, 220, 220});
    } else {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient((Vector2){p.x, p.y}, 20.0f, (Color){255, 205, 65, 65}, (Color){0, 0, 0, 0});
        EndBlendMode();
        DrawRectangle((int)p.x - 10, (int)p.y - 5, 20, 12, (Color){185, 135, 20, 255});
        DrawRectangle((int)p.x - 8, (int)p.y - 8, 16, 10, GOLD);
        DrawRectangleLines((int)p.x - 8, (int)p.y - 8, 16, 10, YELLOW);
    }
}

static void draw_dynamic_lighting_overlay(const WorldState *world, int map_w, int map_h) {
    float t = (float)GetTime();

    /* Iluminacion aditiva de agentes y terminales */
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < world->agent_count; ++i) {
        const Agent *a = &world->agents[i];
        if (a->extracted) continue;
        bool active = (i == (int)world->active_agent_idx);
        float rad = active ? 130.0f : 72.0f;
        unsigned char alpha = active ? 34 : 18;
        DrawCircleGradient((Vector2){a->pos.x, a->pos.y}, rad,
                            (Color){120, 195, 255, alpha}, (Color){0, 0, 0, 0});
    }

    for (int i = 0; i < world->terminal_count; ++i) {
        const Terminal *tm = &world->terminals[i];
        Color glow = tm->hacked ? (Color){60, 245, 145, 42} : (Color){55, 195, 255, 48};
        DrawCircleGradient((Vector2){tm->pos.x, tm->pos.y}, 44.0f, glow, (Color){0, 0, 0, 0});
    }
    EndBlendMode();

    /* Pulso de alarma roja estroboscopica en Lockdown */
    if (world->heat == HEAT_LOCKDOWN && world->mode == SIM_RUNNING) {
        float alarm_pulse = 0.5f + 0.5f * sinf(t * 9.0f);
        unsigned char a = (unsigned char)(14.0f + 36.0f * alarm_pulse);
        DrawRectangle(0, 0, map_w, map_h, (Color){220, 25, 35, a});
        DrawRectangleLinesEx((Rectangle){2, 2, (float)map_w - 4, (float)map_h - 4}, 4.0f, (Color){255, 65, 75, (unsigned char)(a * 3)});
    }

    /* Viñeta oscura en bordes del mapa + scanlines sutiles */
    DrawRectangleGradientV(0, 0, map_w, 34, (Color){4, 6, 10, 145}, (Color){4, 6, 10, 0});
    DrawRectangleGradientV(0, map_h - 34, map_w, 34, (Color){4, 6, 10, 0}, (Color){4, 6, 10, 145});
    DrawRectangleGradientH(0, 0, 34, map_h, (Color){4, 6, 10, 145}, (Color){4, 6, 10, 0});
    DrawRectangleGradientH(map_w - 34, 0, 34, map_h, (Color){4, 6, 10, 0}, (Color){4, 6, 10, 145});

    for (int sy = 0; sy < map_h; sy += 4) {
        DrawLine(0, sy, map_w, sy, (Color){0, 0, 0, 22});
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
        target_tag = (world->level_id == 3) ? "3. DIAMANTE" : "3. BOTIN";
        target_col = (world->level_id == 3) ? SKYBLUE : GOLD;
    } else {
        target_pos = (Vec2){26.0f * TILE_SIZE, 3.0f * TILE_SIZE};
        target_tag = "4. SALIDA";
        target_col = GREEN;
    }

    if (target_tag != NULL) {
        DrawCircleLines((int)target_pos.x, (int)target_pos.y, 18.0f + 5.0f * pulse, target_col);
        ui_draw_text(target_tag, target_pos.x - 30.0f, target_pos.y - 32.0f, 12.0f, target_col);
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
        ui_draw_text("SRV", (float)(rx + 4), (float)(ry + 8), 11.0f, frame_col);

        if (!t->hacked && t->hack_progress > 0.0f) {
            int bar_w = 36;
            DrawRectangle((int)t->pos.x - bar_w / 2, (int)(t->pos.y - t->radius - 10.0f),
                          (int)((float)bar_w * t->hack_progress), 5, GREEN);
        }
    }

    for (int l = 0; l < world->loot_count; ++l) {
        if (world->loot[l].collected) continue;
        draw_loot_item(&world->loot[l], pulse);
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

        ui_draw_text(TextFormat("%d", i + 1), a->pos.x - 13.0f, a->pos.y - 18.0f, 12.0f, trim);

        if (a->carrying_loot) {
            DrawRectangle((int)a->pos.x + 7, (int)a->pos.y - 10, 8, 6, a->carrying_heavy ? ORANGE : GOLD);
        }
    }
}

static void draw_side_panel(WorldState *world, int panel_x, int panel_h, Vector2 mouse, bool mouse_clicked) {
    DrawRectangle(panel_x, 0, PANEL_W, panel_h, (Color){14, 18, 26, 255});
    DrawLine(panel_x, 0, panel_x, panel_h, (Color){52, 64, 84, 255});

    float x = (float)(panel_x + 16);
    float w = (float)(PANEL_W - 32);

    float f_h1   = 23.0f;
    float f_h2   = 18.0f;
    float f_txt  = 17.0f;
    float f_sm   = 15.5f;

    if (world->mode == SIM_PLANNING) {
        ui_draw_text(sim_level_title(world->level_id), x, 14.0f, f_h1, SKYBLUE);
        ui_draw_text(TextFormat("OFFSHORE: $%d", world->career_cash), x, 43.0f, f_h2, GOLD);

        if (draw_ui_button_ex((Rectangle){x + w - 122.0f, 35.0f, 122.0f, 32.0f},
                              "MENU [M]", f_sm,
                              (Color){24, 32, 46, 255}, (Color){38, 52, 74, 255}, SKYBLUE, RAYWHITE,
                              mouse, mouse_clicked)) {
            world->mode = SIM_MENU;
        }

        ui_draw_text("1. ENFOQUE", x, 80.0f, f_h2, LIGHTGRAY);
        bool ghost = (world->approach == APPROACH_GHOST);

        Rectangle ghost_rect = {x, 104.0f, w, 86.0f};
        bool ghost_hover = CheckCollisionPointRec(mouse, ghost_rect);
        if (ghost_hover && mouse_clicked) {
            sim_set_plan(world, APPROACH_GHOST, world->entry);
            ghost = true;
        }
        Color ghost_bg = ghost ? (Color){18, 56, 48, 255}
                       : (ghost_hover ? (Color){26, 35, 50, 255} : (Color){22, 27, 38, 255});
        Color ghost_border = ghost ? GREEN : (ghost_hover ? SKYBLUE : GRAY);
        DrawRectangleRec(ghost_rect, ghost_bg);
        DrawRectangleLinesEx(ghost_rect, ghost ? 2.5f : (ghost_hover ? 2.0f : 1.3f), ghost_border);
        ui_draw_text("SIGILO FANTASMA", x + 12.0f, 112.0f, f_txt, ghost ? GREEN : RAYWHITE);
        ui_draw_text("+ 4 Senuelos | +25% Botin", x + 12.0f, 136.0f, f_sm, LIGHTGRAY);
        ui_draw_text("- Alarma: SWAT en 32s", x + 12.0f, 159.0f, f_sm, (Color){240, 150, 150, 255});

        Rectangle assault_rect = {x, 198.0f, w, 86.0f};
        bool assault_hover = CheckCollisionPointRec(mouse, assault_rect);
        if (assault_hover && mouse_clicked) {
            sim_set_plan(world, APPROACH_LOUD, world->entry);
            ghost = false;
        }
        Color assault_bg = !ghost ? (Color){68, 38, 18, 255}
                        : (assault_hover ? (Color){26, 35, 50, 255} : (Color){22, 27, 38, 255});
        Color assault_border = !ghost ? ORANGE : (assault_hover ? SKYBLUE : GRAY);
        DrawRectangleRec(assault_rect, assault_bg);
        DrawRectangleLinesEx(assault_rect, !ghost ? 2.5f : (assault_hover ? 2.0f : 1.3f), assault_border);
        ui_draw_text("ASALTO COORDINADO", x + 12.0f, 206.0f, f_txt, !ghost ? ORANGE : RAYWHITE);
        ui_draw_text("+ SWAT tarda 75s | Taladro rapido", x + 12.0f, 230.0f, f_sm, LIGHTGRAY);
        ui_draw_text("- Patrullas mas rapidas", x + 12.0f, 253.0f, f_sm, (Color){240, 150, 150, 255});

        ui_draw_text("2. ENTRADA", x, 300.0f, f_h2, LIGHTGRAY);
        bool west = (world->entry == ENTRY_WEST_ALLEY);

        Rectangle west_rect = {x, 324.0f, w, 62.0f};
        bool west_hover = CheckCollisionPointRec(mouse, west_rect);
        if (west_hover && mouse_clicked) {
            sim_set_plan(world, world->approach, ENTRY_WEST_ALLEY);
            west = true;
        }
        Color west_bg = west ? (Color){24, 42, 68, 255}
                       : (west_hover ? (Color){26, 35, 50, 255} : (Color){22, 27, 38, 255});
        Color west_border = west ? SKYBLUE : (west_hover ? GOLD : GRAY);
        DrawRectangleRec(west_rect, west_bg);
        DrawRectangleLinesEx(west_rect, west ? 2.5f : (west_hover ? 2.0f : 1.3f), west_border);
        ui_draw_text("ACCESO OESTE (Seguro)", x + 12.0f, 345.0f, f_txt, west ? SKYBLUE : RAYWHITE);

        Rectangle south_rect = {x, 394.0f, w, 62.0f};
        bool south_hover = CheckCollisionPointRec(mouse, south_rect);
        if (south_hover && mouse_clicked) {
            sim_set_plan(world, world->approach, ENTRY_SOUTH_DUCT);
            west = false;
        }
        Color south_bg = !west ? (Color){24, 42, 68, 255}
                        : (south_hover ? (Color){26, 35, 50, 255} : (Color){22, 27, 38, 255});
        Color south_border = !west ? SKYBLUE : (south_hover ? GOLD : GRAY);
        DrawRectangleRec(south_rect, south_bg);
        DrawRectangleLinesEx(south_rect, !west ? 2.5f : (south_hover ? 2.0f : 1.3f), south_border);
        ui_draw_text("CONDUCTO SUR (Directo)", x + 12.0f, 415.0f, f_txt, !west ? SKYBLUE : RAYWHITE);

        if (draw_ui_button_ex((Rectangle){x, 515.0f, w, 56.0f},
                              "INICIAR GOLPE [ENTER]", 18.5f,
                              (Color){24, 105, 62, 255}, (Color){34, 136, 82, 255}, GREEN, WHITE,
                              mouse, mouse_clicked)) {
            sim_begin_heist(world);
        }
    } else {
        ui_draw_text("OBJETIVOS TACTICOS", x, 12.0f, f_h2, GOLD);
        if (draw_ui_button_ex((Rectangle){x + w - 122.0f, 8.0f, 122.0f, 28.0f},
                              "MENU [M]", 14.5f,
                              (Color){24, 32, 46, 255}, (Color){38, 52, 74, 255}, SKYBLUE, RAYWHITE,
                              mouse, mouse_clicked)) {
            world->mode = SIM_MENU;
        }

        bool step1 = sim_all_terminals_hacked(world);
        bool step2 = world->vault_opened;
        bool step3 = (world->total_cash > 0);

        ui_draw_text(step1 ? "[OK] 1. Red CCTV y SRV" : "[ ] 1. Hackear servidores", x, 40.0f, f_sm, step1 ? GREEN : SKYBLUE);
        ui_draw_text(step2 ? "[OK] 2. Boveda abierta" : "[ ] 2. Taladrar ([3] + [Q])", x, 60.0f, f_sm, step2 ? GREEN : ORANGE);
        ui_draw_text(step3 ? "[OK] 3. Botin asegurado" : "[ ] 3. Robar objetivo ([E])", x, 80.0f, f_sm, step3 ? GREEN : GOLD);
        ui_draw_text(world->squad_follow ? "[X] ESCUADRON: SIGUIENDO" : "[X] ESCUADRON: QUIETO",
                     x, 100.0f, f_sm, world->squad_follow ? SKYBLUE : LIGHTGRAY);

        ui_draw_text("ESCUADRON [1 / 2 / 3 / 4]", x, 124.0f, f_h2, LIGHTGRAY);

        for (int i = 0; i < world->agent_count; ++i) {
            int cy = 144 + i * 54;
            bool active = (i == (int)world->active_agent_idx);
            Color j2, tr2, h2;
            const char *rn2, *sn2, *d2;
            get_agent_palette(world->agents[i].role, world->agents[i].skin_id, &j2, &tr2, &h2, &rn2, &sn2, &d2);

            DrawRectangle((int)x, cy, (int)w, 48, active ? (Color){26, 33, 46, 255} : (Color){19, 23, 32, 255});
            DrawRectangleLinesEx((Rectangle){x, (float)cy, w, 48.0f}, active ? 2.0f : 1.0f,
                                 active ? YELLOW : (Color){48, 56, 70, 255});

            DrawCircle((int)x + 15, cy + 16, 6.0f, tr2);
            ui_draw_text(rn2, x + 28.0f, (float)(cy + 6), f_sm, RAYWHITE);
            ui_draw_text(world->agents[i].carrying_heavy ? "CARGA PESADA" : sn2,
                         x + 28.0f, (float)(cy + 25), 14.0f,
                         world->agents[i].carrying_heavy ? ORANGE : LIGHTGRAY);

            if (world->agents[i].extracted) {
                ui_draw_text("SALVO", x + w - 58.0f, (float)(cy + 12), 14.0f, GREEN);
            } else if (world->agents[i].ability_cooldown > 0.0f) {
                ui_draw_text(TextFormat("%.1fs", world->agents[i].ability_cooldown), x + w - 50.0f, (float)(cy + 12), 14.0f, ORANGE);
            } else {
                ui_draw_text("LISTO", x + w - 52.0f, (float)(cy + 12), 14.0f, GREEN);
            }
        }

        DrawRectangle((int)x, 366, (int)w, 50, (Color){26, 30, 22, 255});
        DrawRectangleLines((int)x, 366, (int)w, 50, GOLD);
        ui_draw_text(TextFormat("BOTIN: $%d", world->total_cash), x + 10.0f, 372.0f, f_txt, GOLD);
        ui_draw_text(TextFormat("OFFSHORE: $%d", world->career_cash), x + 10.0f, 394.0f, 14.5f, LIGHTGRAY);

        ui_draw_text("CONTROLES:", x, 424.0f, f_txt, SKYBLUE);
        ui_draw_text("[WASD] Mover | [1-4] Agente | [X] Seguir", x, 444.0f, 14.5f, LIGHTGRAY);
        ui_draw_text("[E] Puerta/Botin | [Q] Habilidad", x, 463.0f, 14.5f, LIGHTGRAY);
        ui_draw_text(TextFormat("[F] Senuelo (%d) | [SPACE] Pausa", world->decoys_left), x, 482.0f, 14.5f, YELLOW);
        ui_draw_text("[R] Reiniciar | [M] Menu Principal", x, 501.0f, 14.5f, LIGHTGRAY);
    }
}

void ui_render(const WorldState *world_const) {
    WorldState *world = (WorldState *)world_const;
    ensure_textures_loaded();

    float frame_dt = GetFrameTime();
    if (frame_dt > 0.1f) frame_dt = 0.1f;
    update_and_trigger_fx(world, frame_dt);

    if (world->mode != SIM_MENU && IsKeyPressed(KEY_M)) {
        world->mode = SIM_MENU;
    }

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

    bool mouse_clicked = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    Vector2 cam_mouse = GetScreenToWorld2D(GetMousePosition(), cam);

    BeginDrawing();
    ClearBackground((Color){10, 12, 16, 255});
    BeginMode2D(cam);

    DrawRectangle(0, 0, map_w, TOP_BAR_H, (Color){14, 18, 26, 255});
    ui_draw_text(world->radio_msg, 12.0f, 14.0f, 16.0f, (world->heat == HEAT_LOCKDOWN) ? RED : SKYBLUE);

    if (world->level_id == 0) {
        ui_draw_text("FACIL", (float)(map_w - 78), 14.0f, 16.0f, GREEN);
    } else if (world->mode == SIM_PLANNING) {
        ui_draw_text(TextFormat("GOLPE %d", world->level_id), (float)(map_w - 104), 14.0f, 16.0f, YELLOW);
    } else if (world->heat == HEAT_LOCKDOWN) {
        ui_draw_text(TextFormat("SWAT: %.1fs", world->swat_timer), (float)(map_w - 134), 13.0f, 18.0f, RED);
    } else {
        ui_draw_text(world->cctv_hacked ? "CCTV OK" : "SIGILO", (float)(map_w - 92), 14.0f, 16.0f, GREEN);
    }

    float shake_x = (screen_shake > 0.0f) ? randf_range(-screen_shake, screen_shake) : 0.0f;
    float shake_y = (screen_shake > 0.0f) ? randf_range(-screen_shake, screen_shake) : 0.0f;

    Camera2D map_cam = cam;
    map_cam.offset.x += shake_x * scale;
    map_cam.offset.y += ((float)TOP_BAR_H + shake_y) * scale;
    BeginMode2D(map_cam);

    draw_map(world);
    draw_ripples_and_security(world);
    draw_objectives_and_agents(world);
    draw_particles();
    draw_dynamic_lighting_overlay(world, map_w, map_h);
    draw_smart_guidance(world);

    if (world->mode == SIM_PLANNING) {
        DrawRectangle(0, 0, map_w, map_h, (Color){15, 45, 85, 45});
        ui_draw_text("ACCESO OESTE", 24.0f, 12.0f, 14.0f, SKYBLUE);
        ui_draw_text("CONDUCTO SUR", 336.0f, (float)(map_h - 26), 14.0f, SKYBLUE);
    } else if (world->mode == SIM_PAUSED) {
        DrawRectangle(0, 0, map_w, map_h, (Color){10, 12, 18, 120});
        ui_draw_text("PAUSA TACTICA [SPACE]", (float)(map_w / 2 - 145), (float)(map_h / 2 - 14), 24.0f, YELLOW);
    } else if (world->mode == SIM_REPLAY) {
        ui_draw_text(TextFormat("REPLAY %u/%u", world->replay.playback_cursor, world->replay.total_ticks),
                     14.0f, (float)(map_h - 26), 15.0f, SKYBLUE);
    } else if (world->mode == SIM_VICTORY) {
        DrawRectangle(0, 0, map_w, map_h, (Color){10, 34, 24, 215});
        ui_draw_text(TextFormat("OPERACION COMPLETADA - RANGO [%c]", world->final_rank),
                     (float)(map_w / 2 - 230), (float)(map_h / 2 - 62), 26.0f, GREEN);
        ui_draw_text(TextFormat("Botin: $%d  |  Tiempo: %.1fs  |  Neutralizaciones: %d",
                                world->total_cash, (float)world->tick * FIXED_DT, world->takedowns_count),
                     (float)(map_w / 2 - 230), (float)(map_h / 2 - 24), 15.0f, GOLD);
        ui_draw_text("[N] Siguiente Golpe  |  [P] Replay  |  [R] Repetir  |  [M] Menu",
                     (float)(map_w / 2 - 235), (float)(map_h / 2 + 16), 15.0f, RAYWHITE);
    } else if (world->mode == SIM_DEFEAT) {
        DrawRectangle(0, 0, map_w, map_h, (Color){44, 12, 14, 205});
        ui_draw_text("GOLPE FALLIDO", (float)(map_w / 2 - 115), (float)(map_h / 2 - 26), 30.0f, RED);
        ui_draw_text("[P] Ver Replay | [R] Reintentar | [M] Menu",
                     (float)(map_w / 2 - 155), (float)(map_h / 2 + 14), 16.0f, RAYWHITE);
    }

    EndMode2D();

    BeginMode2D(cam);
    draw_side_panel(world, map_w, virtual_h, cam_mouse, mouse_clicked);
    EndMode2D();

    EndDrawing();
}