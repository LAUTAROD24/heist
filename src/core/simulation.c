#include "core/simulation.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static float vec2_dist_sq(Vec2 a, Vec2 b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

static void set_radio(WorldState *world, const char *msg) {
    snprintf(world->radio_msg, sizeof(world->radio_msg), "%s", msg);
    world->radio_timer = 5.0f;
}

const char *sim_level_title(int level_id) {
    switch (level_id) {
        case 0:  return "CASA FRANCA (ENTRENAMIENTO)";
        case 1:  return "BANCO CENTRAL";
        case 2:  return "LA RESERVA FEDERAL";
        case 3:  return "MUSEO IMPERIAL";
        default: return "BANCO CENTRAL";
    }
}

const char *sim_level_difficulty(int level_id) {
    switch (level_id) {
        case 0:  return "FACIL - TUTORIAL";
        case 1:  return "MEDIA - PROFESIONAL";
        case 2:  return "ALTA - SEGURIDAD MAXIMA";
        case 3:  return "EXTREMA - DIAMANTE IMPERIAL";
        default: return "MEDIA";
    }
}

int sim_level_payout(int level_id) {
    switch (level_id) {
        case 0:  return 500000;
        case 1:  return 2500000;
        case 2:  return 5200000;
        case 3:  return 9500000;
        default: return 2500000;
    }
}

const char *sim_loot_name(LootType type) {
    switch (type) {
        case LOOT_CASH_PACK:        return "Fajos de Efectivo";
        case LOOT_GOLD_BARS:        return "Lingotes de Oro";
        case LOOT_PAINTING:         return "Obra Maestra";
        case LOOT_IMPERIAL_DIAMOND: return "DIAMANTE IMPERIAL";
        default:                    return "Botin";
    }
}

int sim_upgrade_cost(UpgradeId id) {
    switch (id) {
        case UPGRADE_PLASMA_DRILL:  return 1500000;
        case UPGRADE_EXTENDED_EMP:  return 1800000;
        case UPGRADE_EXTRA_DECOYS:  return 1200000;
        case UPGRADE_STEALTH_BOOTS: return 2200000;
        default:                    return 1500000;
    }
}

bool sim_buy_upgrade(WorldState *world, UpgradeId id) {
    if (id < 0 || id >= UPGRADE_COUNT) return false;
    if (world->upgrades[id]) return false;
    int cost = sim_upgrade_cost(id);
    if (world->career_cash < cost) return false;
    world->career_cash -= cost;
    world->upgrades[id] = true;
    return true;
}

bool sim_all_terminals_hacked(const WorldState *world) {
    for (int i = 0; i < world->terminal_count; ++i) {
        if (!world->terminals[i].hacked) return false;
    }
    return true;
}

bool sim_is_point_visible_to_squad(const WorldState *world, Vec2 pt) {
    if (world->cctv_hacked || world->level_id == 0) return true;
    const float sight_radius_sq = 290.0f * 290.0f;
    for (int i = 0; i < world->agent_count; ++i) {
        const Agent *a = &world->agents[i];
        if (!a->active || a->extracted) continue;
        if (vec2_dist_sq(a->pos, pt) <= sight_radius_sq &&
            map_has_line_of_sight(&world->map, a->pos, pt)) {
            return true;
        }
    }
    return false;
}

static char compute_heist_rank(const WorldState *world) {
    float seconds = (float)world->tick * FIXED_DT;
    int score = 0;
    if (world->heat == HEAT_GHOST) score += 50;
    if (seconds < 60.0f) score += 30;
    else if (seconds < 105.0f) score += 15;
    if (world->takedowns_count >= 1) score += 15;

    bool all_loot = true;
    for (int i = 0; i < world->loot_count; ++i) {
        if (!world->loot[i].collected) all_loot = false;
    }
    if (all_loot) score += 15;

    if (score >= 95) return 'S';
    if (score >= 70) return 'A';
    if (score >= 45) return 'B';
    return 'C';
}

static bool is_tile_occupied_by_entity(const WorldState *world, int gx, int gy) {
    float min_x = (float)gx * TILE_SIZE;
    float max_x = min_x + TILE_SIZE;
    float min_y = (float)gy * TILE_SIZE;
    float max_y = min_y + TILE_SIZE;

    for (int i = 0; i < world->agent_count; ++i) {
        if (!world->agents[i].active || world->agents[i].extracted) continue;
        Vec2 p = world->agents[i].pos;
        float r = world->agents[i].radius;
        float cx = fmaxf(min_x, fminf(p.x, max_x));
        float cy = fmaxf(min_y, fminf(p.y, max_y));
        float dx = p.x - cx;
        float dy = p.y - cy;
        if (dx * dx + dy * dy < r * r) return true;
    }

    for (int i = 0; i < world->guard_count; ++i) {
        if (world->guards[i].state == GUARD_UNCONSCIOUS) continue;
        Vec2 p = world->guards[i].pos;
        float r = world->guards[i].radius;
        float cx = fmaxf(min_x, fminf(p.x, max_x));
        float cy = fmaxf(min_y, fminf(p.y, max_y));
        float dx = p.x - cx;
        float dy = p.y - cy;
        if (dx * dx + dy * dy < r * r) return true;
    }
    return false;
}

static void spawn_ripple(WorldState *world, Vec2 pos, float max_radius, bool is_emp) {
    for (int i = 0; i < MAX_RIPPLES; ++i) {
        if (world->ripples[i].alpha <= 0.0f) {
            world->ripples[i] = (SoundRipple){pos, 8.0f, max_radius, 1.0f, is_emp};
            return;
        }
    }
}

static void emit_sound_attract(WorldState *world, Vec2 origin, float radius, bool is_emp, bool strong_attract) {
    spawn_ripple(world, origin, radius, is_emp);
    if (is_emp) return;

    for (int i = 0; i < world->guard_count; ++i) {
        Guard *g = &world->guards[i];
        if (g->state == GUARD_UNCONSCIOUS) continue;
        bool eligible = (g->state == GUARD_PATROL) || (strong_attract && g->state == GUARD_SUSPICIOUS);
        if (eligible && vec2_dist_sq(g->pos, origin) <= radius * radius) {
            g->state = GUARD_SUSPICIOUS;
            g->alert_meter = strong_attract ? 0.65f : 0.55f;
            g->last_known_pos = origin;
        }
    }
}

static void trigger_lockdown(WorldState *world, const char *reason) {
    if (world->level_id == 0) {
        if (world->heat != HEAT_LOCKDOWN) {
            world->heat = HEAT_LOCKDOWN;
            world->swat_timer = 180.0f;
            world->last_sfx = SFX_ALARM;
            set_radio(world, "ENTRENAMIENTO: Alerta detectada! Usa [F] Senuelo o [2] EMP para practicar.");
        }
        return;
    }
    if (world->heat == HEAT_LOCKDOWN) return;
    world->heat = HEAT_LOCKDOWN;
    world->swat_timer = (world->approach == APPROACH_LOUD) ? 75.0f : 32.0f;
    world->last_sfx = SFX_ALARM;
    set_radio(world, reason);
}

static void apply_plan_modifiers(WorldState *world) {
    if (world->entry == ENTRY_WEST_ALLEY) {
        world->agents[0].pos = (Vec2){2.2f * TILE_SIZE, 2.2f * TILE_SIZE};
        world->agents[1].pos = (Vec2){2.2f * TILE_SIZE, 3.8f * TILE_SIZE};
        world->agents[2].pos = (Vec2){2.2f * TILE_SIZE, 5.4f * TILE_SIZE};
        world->agents[3].pos = (Vec2){2.2f * TILE_SIZE, 7.0f * TILE_SIZE};
    } else {
        world->agents[0].pos = (Vec2){11.4f * TILE_SIZE, 15.8f * TILE_SIZE};
        world->agents[1].pos = (Vec2){12.4f * TILE_SIZE, 15.8f * TILE_SIZE};
        world->agents[2].pos = (Vec2){13.4f * TILE_SIZE, 15.8f * TILE_SIZE};
        world->agents[3].pos = (Vec2){14.4f * TILE_SIZE, 15.8f * TILE_SIZE};
    }

    int extra_decoys = world->upgrades[UPGRADE_EXTRA_DECOYS] ? 2 : 0;

    if (world->level_id == 0) {
        world->swat_timer = 180.0f;
        world->decoys_left = 6 + extra_decoys;
        for (int c = 0; c < world->camera_count; ++c) {
            world->cameras[c].vision_range = 115.0f;
        }
        for (int g = 0; g < world->guard_count; ++g) {
            world->guards[g].move_speed *= 0.75f;
            world->guards[g].vision_range = 125.0f;
        }
        return;
    }

    if (world->approach == APPROACH_GHOST) {
        world->swat_timer = 32.0f;
        world->decoys_left = 4 + extra_decoys;
        for (int t = 0; t < world->terminal_count; ++t) {
            world->terminals[t].hack_progress = 0.35f;
        }
        for (int c = 0; c < world->camera_count; ++c) {
            world->cameras[c].vision_range = 105.0f;
        }
        for (int a = 0; a < world->agent_count; ++a) {
            world->agents[a].speed *= 1.15f;
        }
    } else {
        world->swat_timer = 75.0f;
        world->decoys_left = 2 + extra_decoys;
        for (int a = 0; a < world->agent_count; ++a) {
            world->agents[a].ability_max_cd *= 0.70f;
        }
        for (int g = 0; g < world->guard_count; ++g) {
            world->guards[g].move_speed *= 1.18f;
        }
    }

    if (world->upgrades[UPGRADE_STEALTH_BOOTS]) {
        for (int a = 0; a < world->agent_count; ++a) {
            world->agents[a].speed *= 1.12f;
        }
    }
}

static void build_level_training(WorldState *world) {
    for (int y = 1; y <= 8; ++y) world->map.tiles[y][4] = TILE_WALL;
    for (int x = 1; x <= 4; ++x) world->map.tiles[8][x] = TILE_WALL;
    world->map.tiles[4][4] = TILE_DOOR_CLOSED;

    for (int x = 10; x <= 15; ++x) world->map.tiles[14][x] = TILE_WALL;
    world->map.tiles[15][10] = TILE_WALL;
    world->map.tiles[16][10] = TILE_WALL;
    world->map.tiles[15][15] = TILE_WALL;
    world->map.tiles[16][15] = TILE_WALL;
    world->map.tiles[14][12] = TILE_DOOR_CLOSED;

    for (int x = 13; x <= 18; ++x) world->map.tiles[6][x] = TILE_WALL;
    for (int y = 2; y <= 6; ++y)  world->map.tiles[y][13] = TILE_WALL;
    world->map.tiles[4][13] = TILE_DOOR_CLOSED;

    for (int x = 18; x <= 25; ++x) {
        world->map.tiles[9][x]  = TILE_WALL;
        world->map.tiles[15][x] = TILE_WALL;
    }
    for (int y = 9; y <= 15; ++y) {
        world->map.tiles[y][18] = TILE_WALL;
        world->map.tiles[y][25] = TILE_WALL;
    }
    world->map.tiles[12][18] = TILE_VAULT_DOOR;

    world->map.tiles[2][25] = TILE_EXTRACTION;
    world->map.tiles[2][26] = TILE_EXTRACTION;
    world->map.tiles[3][25] = TILE_EXTRACTION;
    world->map.tiles[3][26] = TILE_EXTRACTION;

    world->terminal_count = 1;
    terminal_init(&world->terminals[0], (Vec2){15.8f * TILE_SIZE, 3.8f * TILE_SIZE}, 1.6f);

    world->loot_count = 2;
    world->loot[0] = (LootBag){(Vec2){21.2f * TILE_SIZE, 11.5f * TILE_SIZE}, 300000, LOOT_CASH_PACK, false, false, false};
    world->loot[1] = (LootBag){(Vec2){22.8f * TILE_SIZE, 13.0f * TILE_SIZE}, 200000, LOOT_GOLD_BARS, true,  false, false};

    world->camera_count = 1;
    camera_init(&world->cameras[0], (Vec2){17.2f * TILE_SIZE, 8.5f * TILE_SIZE}, 3.14f, 1.0f);

    world->laser_count = 0;

    world->guard_count = 2;
    Vec2 wp1[2] = {{7.0f * TILE_SIZE, 12.0f * TILE_SIZE}, {7.0f * TILE_SIZE, 4.0f * TILE_SIZE}};
    guard_init(&world->guards[0], wp1[0], wp1, 2);

    Vec2 wp2[2] = {{16.5f * TILE_SIZE, 10.5f * TILE_SIZE}, {16.5f * TILE_SIZE, 15.0f * TILE_SIZE}};
    guard_init(&world->guards[1], wp2[0], wp2, 2);
}

static void build_level_one(WorldState *world) {
    for (int y = 1; y <= 8; ++y) world->map.tiles[y][4] = TILE_WALL;
    for (int x = 1; x <= 4; ++x) world->map.tiles[8][x] = TILE_WALL;
    world->map.tiles[4][4] = TILE_DOOR_CLOSED;

    for (int y = 2; y <= 13; ++y) world->map.tiles[y][9] = TILE_WALL;
    world->map.tiles[6][9]  = TILE_DOOR_CLOSED;
    world->map.tiles[11][9] = TILE_DOOR_CLOSED;

    for (int x = 10; x <= 15; ++x) world->map.tiles[14][x] = TILE_WALL;
    world->map.tiles[15][10] = TILE_WALL;
    world->map.tiles[16][10] = TILE_WALL;
    world->map.tiles[15][15] = TILE_WALL;
    world->map.tiles[16][15] = TILE_WALL;
    world->map.tiles[14][12] = TILE_DOOR_CLOSED;

    for (int x = 13; x <= 19; ++x) world->map.tiles[6][x] = TILE_WALL;
    for (int y = 2; y <= 6; ++y)  world->map.tiles[y][13] = TILE_WALL;
    world->map.tiles[4][13] = TILE_DOOR_CLOSED;

    for (int x = 18; x <= 25; ++x) {
        world->map.tiles[9][x]  = TILE_WALL;
        world->map.tiles[15][x] = TILE_WALL;
    }
    for (int y = 9; y <= 15; ++y) {
        world->map.tiles[y][18] = TILE_WALL;
        world->map.tiles[y][25] = TILE_WALL;
    }
    world->map.tiles[12][18] = TILE_VAULT_DOOR;

    world->map.tiles[2][25] = TILE_EXTRACTION;
    world->map.tiles[2][26] = TILE_EXTRACTION;
    world->map.tiles[3][25] = TILE_EXTRACTION;
    world->map.tiles[3][26] = TILE_EXTRACTION;

    world->terminal_count = 1;
    terminal_init(&world->terminals[0], (Vec2){16.8f * TILE_SIZE, 3.5f * TILE_SIZE}, 2.5f);

    world->loot_count = 3;
    world->loot[0] = (LootBag){(Vec2){21.0f * TILE_SIZE, 11.2f * TILE_SIZE}, 1000000, LOOT_GOLD_BARS, true,  false, false};
    world->loot[1] = (LootBag){(Vec2){23.2f * TILE_SIZE, 12.5f * TILE_SIZE}, 850000,  LOOT_CASH_PACK, false, false, false};
    world->loot[2] = (LootBag){(Vec2){21.0f * TILE_SIZE, 13.8f * TILE_SIZE}, 650000,  LOOT_CASH_PACK, false, false, false};

    world->camera_count = 2;
    camera_init(&world->cameras[0], (Vec2){12.3f * TILE_SIZE, 1.3f * TILE_SIZE}, 1.57f, 1.3f);
    camera_init(&world->cameras[1], (Vec2){17.5f * TILE_SIZE, 8.5f * TILE_SIZE}, 3.14f, 1.2f);

    world->guard_count = 3;
    Vec2 wp1[2] = {{6.5f * TILE_SIZE, 13.5f * TILE_SIZE}, {6.5f * TILE_SIZE, 3.0f * TILE_SIZE}};
    guard_init(&world->guards[0], wp1[0], wp1, 2);

    Vec2 wp2[2] = {{11.5f * TILE_SIZE, 7.8f * TILE_SIZE}, {16.2f * TILE_SIZE, 12.2f * TILE_SIZE}};
    guard_init(&world->guards[1], wp2[0], wp2, 2);

    Vec2 wp3[2] = {{21.5f * TILE_SIZE, 3.5f * TILE_SIZE}, {21.5f * TILE_SIZE, 7.5f * TILE_SIZE}};
    guard_init(&world->guards[2], wp3[0], wp3, 2);
}

static void build_level_two(WorldState *world) {
    for (int y = 1; y <= 8; ++y) world->map.tiles[y][4] = TILE_WALL;
    for (int x = 1; x <= 4; ++x) world->map.tiles[8][x] = TILE_WALL;
    world->map.tiles[4][4] = TILE_DOOR_CLOSED;

    for (int x = 10; x <= 15; ++x) world->map.tiles[14][x] = TILE_WALL;
    world->map.tiles[15][10] = TILE_WALL;
    world->map.tiles[16][10] = TILE_WALL;
    world->map.tiles[15][15] = TILE_WALL;
    world->map.tiles[16][15] = TILE_WALL;
    world->map.tiles[14][12] = TILE_DOOR_CLOSED;

    for (int y = 2; y <= 11; ++y) world->map.tiles[y][8] = TILE_WALL;
    world->map.tiles[5][8]  = TILE_DOOR_CLOSED;
    world->map.tiles[10][8] = TILE_DOOR_CLOSED;

    for (int x = 12; x <= 17; ++x) world->map.tiles[5][x] = TILE_WALL;
    for (int y = 1; y <= 5; ++y)  world->map.tiles[y][12] = TILE_WALL;
    world->map.tiles[3][12] = TILE_DOOR_CLOSED;

    for (int x = 11; x <= 15; ++x) world->map.tiles[10][x] = TILE_WALL;
    world->map.tiles[11][11] = TILE_WALL;
    world->map.tiles[12][11] = TILE_WALL;
    world->map.tiles[11][15] = TILE_WALL;
    world->map.tiles[10][13] = TILE_DOOR_CLOSED;

    for (int x = 18; x <= 25; ++x) {
        world->map.tiles[9][x]  = TILE_WALL;
        world->map.tiles[15][x] = TILE_WALL;
    }
    for (int y = 9; y <= 15; ++y) {
        world->map.tiles[y][18] = TILE_WALL;
        world->map.tiles[y][25] = TILE_WALL;
    }
    world->map.tiles[12][18] = TILE_VAULT_DOOR;

    world->map.tiles[2][25] = TILE_EXTRACTION;
    world->map.tiles[2][26] = TILE_EXTRACTION;
    world->map.tiles[3][25] = TILE_EXTRACTION;
    world->map.tiles[3][26] = TILE_EXTRACTION;

    world->terminal_count = 2;
    terminal_init(&world->terminals[0], (Vec2){15.5f * TILE_SIZE, 2.8f * TILE_SIZE}, 2.4f);
    terminal_init(&world->terminals[1], (Vec2){13.2f * TILE_SIZE, 12.0f * TILE_SIZE}, 2.4f);

    world->loot_count = 4;
    world->loot[0] = (LootBag){(Vec2){21.0f * TILE_SIZE, 11.0f * TILE_SIZE}, 2200000, LOOT_GOLD_BARS, true,  false, false};
    world->loot[1] = (LootBag){(Vec2){23.5f * TILE_SIZE, 12.5f * TILE_SIZE}, 1800000, LOOT_GOLD_BARS, true,  false, false};
    world->loot[2] = (LootBag){(Vec2){21.0f * TILE_SIZE, 14.0f * TILE_SIZE}, 1200000, LOOT_CASH_PACK, false, false, false};
    world->loot[3] = (LootBag){(Vec2){10.2f * TILE_SIZE, 2.2f * TILE_SIZE},  750000,  LOOT_PAINTING,  false, false, false};

    world->camera_count = 3;
    camera_init(&world->cameras[0], (Vec2){11.2f * TILE_SIZE, 1.3f * TILE_SIZE}, 1.57f, 1.4f);
    camera_init(&world->cameras[1], (Vec2){17.5f * TILE_SIZE, 8.2f * TILE_SIZE}, 3.14f, 1.3f);
    camera_init(&world->cameras[2], (Vec2){24.2f * TILE_SIZE, 5.2f * TILE_SIZE}, 2.35f, 1.2f);

    world->laser_count = 2;
    laser_init(&world->lasers[0], (Vec2){9.0f * TILE_SIZE, 7.5f * TILE_SIZE},
               (Vec2){17.8f * TILE_SIZE, 7.5f * TILE_SIZE}, 3.4f, 0.0f);
    laser_init(&world->lasers[1], (Vec2){19.0f * TILE_SIZE, 5.5f * TILE_SIZE},
               (Vec2){24.5f * TILE_SIZE, 5.5f * TILE_SIZE}, 3.4f, 1.7f);

    world->guard_count = 4;
    Vec2 wp1[2] = {{6.2f * TILE_SIZE, 13.5f * TILE_SIZE}, {6.2f * TILE_SIZE, 2.5f * TILE_SIZE}};
    guard_init(&world->guards[0], wp1[0], wp1, 2);

    Vec2 wp2[2] = {{10.2f * TILE_SIZE, 6.2f * TILE_SIZE}, {16.5f * TILE_SIZE, 6.2f * TILE_SIZE}};
    guard_init(&world->guards[1], wp2[0], wp2, 2);

    Vec2 wp3[2] = {{16.8f * TILE_SIZE, 10.5f * TILE_SIZE}, {16.8f * TILE_SIZE, 15.5f * TILE_SIZE}};
    guard_init(&world->guards[2], wp3[0], wp3, 2);
    world->guards[2].armored = true;

    Vec2 wp4[2] = {{21.5f * TILE_SIZE, 3.0f * TILE_SIZE}, {21.5f * TILE_SIZE, 7.5f * TILE_SIZE}};
    guard_init(&world->guards[3], wp4[0], wp4, 2);
}

static void build_level_three(WorldState *world) {
    /* Golpe 3 - Extrema: Museo Imperial (Diamante Imperial en vitrina + Obras de Arte) */
    for (int y = 1; y <= 8; ++y) world->map.tiles[y][4] = TILE_WALL;
    for (int x = 1; x <= 4; ++x) world->map.tiles[8][x] = TILE_WALL;
    world->map.tiles[4][4] = TILE_DOOR_CLOSED;

    for (int x = 10; x <= 15; ++x) world->map.tiles[14][x] = TILE_WALL;
    world->map.tiles[15][10] = TILE_WALL;
    world->map.tiles[16][10] = TILE_WALL;
    world->map.tiles[15][15] = TILE_WALL;
    world->map.tiles[16][15] = TILE_WALL;
    world->map.tiles[14][12] = TILE_DOOR_CLOSED;

    for (int y = 2; y <= 12; ++y) world->map.tiles[y][8] = TILE_WALL;
    world->map.tiles[4][8]  = TILE_DOOR_CLOSED;
    world->map.tiles[11][8] = TILE_DOOR_CLOSED;

    for (int x = 11; x <= 17; ++x) world->map.tiles[5][x] = TILE_WALL;
    for (int y = 1; y <= 5; ++y)  world->map.tiles[y][11] = TILE_WALL;
    world->map.tiles[3][11] = TILE_DOOR_CLOSED;

    for (int x = 11; x <= 15; ++x) world->map.tiles[10][x] = TILE_WALL;
    world->map.tiles[11][11] = TILE_WALL;
    world->map.tiles[12][11] = TILE_WALL;
    world->map.tiles[11][15] = TILE_WALL;
    world->map.tiles[10][13] = TILE_DOOR_CLOSED;

    for (int x = 18; x <= 25; ++x) {
        world->map.tiles[9][x]  = TILE_WALL;
        world->map.tiles[15][x] = TILE_WALL;
    }
    for (int y = 9; y <= 15; ++y) {
        world->map.tiles[y][18] = TILE_WALL;
        world->map.tiles[y][25] = TILE_WALL;
    }
    world->map.tiles[12][18] = TILE_VAULT_DOOR;

    world->map.tiles[2][25] = TILE_EXTRACTION;
    world->map.tiles[2][26] = TILE_EXTRACTION;
    world->map.tiles[3][25] = TILE_EXTRACTION;
    world->map.tiles[3][26] = TILE_EXTRACTION;

    world->terminal_count = 3;
    terminal_init(&world->terminals[0], (Vec2){14.5f * TILE_SIZE, 2.5f * TILE_SIZE}, 2.2f);
    terminal_init(&world->terminals[1], (Vec2){16.5f * TILE_SIZE, 2.5f * TILE_SIZE}, 2.2f);
    terminal_init(&world->terminals[2], (Vec2){13.2f * TILE_SIZE, 12.0f * TILE_SIZE}, 2.2f);

    world->loot_count = 5;
    world->loot[0] = (LootBag){(Vec2){22.2f * TILE_SIZE, 12.2f * TILE_SIZE}, 4500000, LOOT_IMPERIAL_DIAMOND, false, true,  false};
    world->loot[1] = (LootBag){(Vec2){20.2f * TILE_SIZE, 10.8f * TILE_SIZE}, 1800000, LOOT_GOLD_BARS,        true,  false, false};
    world->loot[2] = (LootBag){(Vec2){23.8f * TILE_SIZE, 13.8f * TILE_SIZE}, 1400000, LOOT_CASH_PACK,        false, false, false};
    world->loot[3] = (LootBag){(Vec2){9.6f * TILE_SIZE,  2.4f * TILE_SIZE},  950000,  LOOT_PAINTING,         false, false, false};
    world->loot[4] = (LootBag){(Vec2){23.5f * TILE_SIZE, 2.2f * TILE_SIZE},  850000,  LOOT_PAINTING,         false, false, false};

    world->camera_count = 4;
    camera_init(&world->cameras[0], (Vec2){9.6f * TILE_SIZE, 1.3f * TILE_SIZE}, 1.57f, 1.5f);
    camera_init(&world->cameras[1], (Vec2){17.5f * TILE_SIZE, 8.2f * TILE_SIZE}, 3.14f, 1.4f);
    camera_init(&world->cameras[2], (Vec2){24.2f * TILE_SIZE, 4.5f * TILE_SIZE}, 2.45f, 1.3f);
    camera_init(&world->cameras[3], (Vec2){19.0f * TILE_SIZE, 1.3f * TILE_SIZE}, 1.57f, 1.2f);

    world->laser_count = 3;
    laser_init(&world->lasers[0], (Vec2){9.0f * TILE_SIZE, 7.2f * TILE_SIZE},
               (Vec2){17.8f * TILE_SIZE, 7.2f * TILE_SIZE}, 2.8f, 0.0f);
    laser_init(&world->lasers[1], (Vec2){19.0f * TILE_SIZE, 4.8f * TILE_SIZE},
               (Vec2){24.5f * TILE_SIZE, 4.8f * TILE_SIZE}, 2.8f, 1.1f);
    laser_init(&world->lasers[2], (Vec2){19.0f * TILE_SIZE, 7.2f * TILE_SIZE},
               (Vec2){24.5f * TILE_SIZE, 7.2f * TILE_SIZE}, 2.8f, 2.0f);

    world->guard_count = 5;
    Vec2 wp1[2] = {{6.2f * TILE_SIZE, 13.5f * TILE_SIZE}, {6.2f * TILE_SIZE, 2.2f * TILE_SIZE}};
    guard_init(&world->guards[0], wp1[0], wp1, 2);

    Vec2 wp2[2] = {{9.8f * TILE_SIZE, 5.8f * TILE_SIZE}, {16.8f * TILE_SIZE, 5.8f * TILE_SIZE}};
    guard_init(&world->guards[1], wp2[0], wp2, 2);

    Vec2 wp3[2] = {{16.8f * TILE_SIZE, 10.5f * TILE_SIZE}, {16.8f * TILE_SIZE, 15.5f * TILE_SIZE}};
    guard_init(&world->guards[2], wp3[0], wp3, 2);
    world->guards[2].armored = true;

    Vec2 wp4[2] = {{21.5f * TILE_SIZE, 2.5f * TILE_SIZE}, {21.5f * TILE_SIZE, 7.8f * TILE_SIZE}};
    guard_init(&world->guards[3], wp4[0], wp4, 2);

    Vec2 wp5[2] = {{9.6f * TILE_SIZE, 15.5f * TILE_SIZE}, {16.5f * TILE_SIZE, 15.5f * TILE_SIZE}};
    guard_init(&world->guards[4], wp5[0], wp5, 2);
    world->guards[4].armored = true;
}

void sim_select_level(WorldState *world, int level_id) {
    if (level_id < 0 || level_id > 3) level_id = 1;
    world->selected_level = level_id;
}

void sim_open_menu(WorldState *world) {
    world->mode = SIM_MENU;
}

void sim_open_tutorial(WorldState *world) {
    world->mode = SIM_TUTORIAL;
}

void sim_start_loading(WorldState *world, int level_id) {
    if (level_id < 0 || level_id > 3) level_id = world->selected_level;
    world->selected_level = level_id;
    world->level_id = level_id;
    world->mode = SIM_LOADING;
    world->loading_timer = 0.0f;
    world->loading_duration = 1.35f;
}

void sim_cycle_agent_skin(WorldState *world, uint8_t agent_idx) {
    if (agent_idx >= MAX_AGENTS) return;
    world->agent_skins[agent_idx] = (uint8_t)((world->agent_skins[agent_idx] + 1u) % 2u);
}

void sim_init_level(WorldState *world, int level_id, uint32_t seed) {
    ReplayLog saved_replay = world->replay;
    bool preserve_replay = (world->mode == SIM_REPLAY);
    int saved_career     = world->career_cash;
    uint8_t saved_skins[MAX_AGENTS];
    bool saved_upgrades[UPGRADE_COUNT];
    memcpy(saved_skins, world->agent_skins, sizeof(saved_skins));
    memcpy(saved_upgrades, world->upgrades, sizeof(saved_upgrades));

    int target_level = preserve_replay ? saved_replay.level_id : level_id;
    if (target_level < 0 || target_level > 3) target_level = 1;

    HeistApproach prev_approach = preserve_replay ? saved_replay.approach : world->approach;
    EntryPoint    prev_entry    = preserve_replay ? saved_replay.entry    : world->entry;

    memset(world, 0, sizeof(WorldState));
    memcpy(world->agent_skins, saved_skins, sizeof(saved_skins));
    memcpy(world->upgrades, saved_upgrades, sizeof(saved_upgrades));
    world->seed             = seed;
    world->level_id         = target_level;
    world->selected_level   = target_level;
    world->career_cash      = saved_career;
    world->mode             = preserve_replay ? SIM_REPLAY : SIM_PLANNING;
    world->approach         = prev_approach;
    world->entry            = prev_entry;
    world->heat             = HEAT_GHOST;
    world->decoys_left      = 3;
    world->loading_duration = 1.35f;
    world->final_rank       = 'B';

    if (preserve_replay) {
        world->replay = saved_replay;
        replay_start_playback(&world->replay);
    } else {
        replay_init(&world->replay, seed);
    }

    map_init_default(&world->map, 28, 18);

    if (target_level == 0) {
        build_level_training(world);
    } else if (target_level == 1) {
        build_level_one(world);
    } else if (target_level == 2) {
        build_level_two(world);
    } else {
        build_level_three(world);
    }

    map_snapshot_initial(&world->map);

    world->agent_count = 4;
    agent_init(&world->agents[0], ROLE_INFILTRATOR, world->agent_skins[0], (Vec2){2.2f * TILE_SIZE, 2.2f * TILE_SIZE});
    agent_init(&world->agents[1], ROLE_HACKER,      world->agent_skins[1], (Vec2){2.2f * TILE_SIZE, 3.8f * TILE_SIZE});
    agent_init(&world->agents[2], ROLE_BREACHER,    world->agent_skins[2], (Vec2){2.2f * TILE_SIZE, 5.4f * TILE_SIZE});
    agent_init(&world->agents[3], ROLE_GHOST,       world->agent_skins[3], (Vec2){2.2f * TILE_SIZE, 7.0f * TILE_SIZE});

    apply_plan_modifiers(world);

    if (target_level == 0) {
        set_radio(world, "ENTRENAMIENTO (FACIL): Practica roles [1-4], hackeo, taladro y extraccion.");
    } else if (target_level == 1) {
        set_radio(world, "GOLPE 1 - BANCO CENTRAL: Planifica el asalto y lanza el equipo.");
    } else if (target_level == 2) {
        set_radio(world, "GOLPE 2 - RESERVA FEDERAL: Laseres activos y guardias blindados.");
    } else {
        set_radio(world, "GOLPE 3 - MUSEO IMPERIAL: Asegura el Diamante Imperial en vitrina.");
    }
}

void sim_init_level_one(WorldState *world, uint32_t seed) {
    world->career_cash = 0;
    memset(world->upgrades, 0, sizeof(world->upgrades));
    sim_init_level(world, 1, seed);
}

void sim_advance_next_level(WorldState *world) {
    int next = (world->level_id + 1) % 4;
    if (next == 0) next = 1;
    sim_start_loading(world, next);
}

void sim_set_plan(WorldState *world, HeistApproach approach, EntryPoint entry) {
    if (world->mode != SIM_PLANNING) return;
    if (world->approach == approach && world->entry == entry) return;
    world->approach = approach;
    world->entry    = entry;
    sim_init_level(world, world->level_id, world->seed);
}

void sim_begin_heist(WorldState *world) {
    if (world->mode != SIM_PLANNING) return;
    replay_set_plan(&world->replay, world->level_id, world->approach, world->entry);
    world->mode = SIM_RUNNING;
    if (world->level_id == 0) {
        set_radio(world, "INSTRUCTOR: Circuito iniciado. Usa [1-4] o [X] para mover el escuadron.");
    } else if (world->approach == APPROACH_GHOST) {
        set_radio(world, "MASTERMIND: Modo Fantasma activo. Cierren puertas y escondan cuerpos.");
    } else {
        set_radio(world, "MASTERMIND: Interferencia activa. Tenemos 75s si salta la alarma.");
    }
}

void sim_enter_replay(WorldState *world) {
    if (world->replay.total_ticks == 0) return;
    world->mode = SIM_REPLAY;
    sim_init_level(world, world->replay.level_id, world->replay.seed);
}

static void throw_decoy(WorldState *world, const Agent *agent) {
    if (world->decoys_left <= 0) return;
    world->decoys_left--;
    Vec2 target = {
        agent->pos.x + cosf(agent->facing_angle) * 96.0f,
        agent->pos.y + sinf(agent->facing_angle) * 96.0f
    };
    target = map_resolve_collision(&world->map, target, 8.0f);
    emit_sound_attract(world, target, 240.0f, false, false);
    world->last_sfx = SFX_DECOY;
    set_radio(world, "EQUIPO: Senuelo sonoro lanzado. Atrayendo patrullas cercanas.");
}

static void use_role_ability(WorldState *world, Agent *agent) {
    if (agent->ability_cooldown > 0.0f) return;

    if (agent->role == ROLE_INFILTRATOR) {
        for (int i = 0; i < world->guard_count; ++i) {
            Guard *g = &world->guards[i];
            if (g->state == GUARD_UNCONSCIOUS || g->state == GUARD_ALERT) continue;
            float reach = agent->radius + g->radius + 20.0f;
            if (vec2_dist_sq(agent->pos, g->pos) <= reach * reach) {
                if (g->armored) {
                    set_radio(world, "INFILTRATOR: Casco blindado! Usa [F] Senuelo o [4] Ghost.");
                    return;
                }
                g->state = GUARD_UNCONSCIOUS;
                g->unconscious_timer = 38.0f;
                g->alert_meter = 0.0f;
                world->takedowns_count++;
                agent->ability_cooldown = agent->ability_max_cd;
                world->last_sfx = SFX_TAKEDOWN;
                set_radio(world, "INFILTRATOR: Guardia neutralizado en silencio.");
                return;
            }
        }
    } else if (agent->role == ROLE_HACKER) {
        float emp_dur = world->upgrades[UPGRADE_EXTENDED_EMP] ? 22.0f : 14.0f;
        bool hit_any = false;
        for (int c = 0; c < world->camera_count; ++c) {
            if (vec2_dist_sq(agent->pos, world->cameras[c].pos) <= 250.0f * 250.0f) {
                world->cameras[c].disabled_timer = emp_dur;
                hit_any = true;
            }
        }
        for (int l = 0; l < world->laser_count; ++l) {
            Vec2 mid = {
                (world->lasers[l].start.x + world->lasers[l].end.x) * 0.5f,
                (world->lasers[l].start.y + world->lasers[l].end.y) * 0.5f
            };
            if (vec2_dist_sq(agent->pos, mid) <= 270.0f * 270.0f) {
                world->lasers[l].disabled_timer = emp_dur;
                hit_any = true;
            }
        }
        for (int i = 0; i < world->loot_count; ++i) {
            if (!world->loot[i].collected && world->loot[i].glass_cased &&
                vec2_dist_sq(agent->pos, world->loot[i].pos) <= 130.0f * 130.0f) {
                world->loot[i].glass_cased = false;
                hit_any = true;
            }
        }
        if (hit_any) {
            agent->ability_cooldown = agent->ability_max_cd;
            emit_sound_attract(world, agent->pos, 240.0f, true, false);
            world->last_sfx = SFX_EMP;
            set_radio(world, "HACKER: Pulso EMP activo. Sistemas y vitrinas anulados.");
        }
    } else if (agent->role == ROLE_BREACHER) {
        Vec2 vault_pos = {18.5f * TILE_SIZE, 12.5f * TILE_SIZE};
        if (vec2_dist_sq(agent->pos, vault_pos) <= 56.0f * 56.0f && !world->vault_opened) {
            if (!sim_all_terminals_hacked(world)) {
                set_radio(world, "BREACHER: El sello magnetico sigue activo! Hackeen todos los SRV primero.");
                return;
            }
            float drill_step = (world->level_id == 0 || world->approach == APPROACH_LOUD) ? 0.50f : 0.30f;
            if (world->upgrades[UPGRADE_PLASMA_DRILL]) drill_step *= 1.45f;
            world->vault_drill += drill_step;
            agent->ability_cooldown = agent->ability_max_cd;
            emit_sound_attract(world, vault_pos, 320.0f, false, false);
            world->last_sfx = SFX_DRILL;

            if (world->vault_drill >= 1.0f) {
                world->vault_drill = 1.0f;
                world->vault_opened = true;
                world->map.tiles[12][18] = TILE_DOOR_OPEN;
                set_radio(world, "BREACHER: Boveda abierta! Agarren el botin [E] y salgan.");
            } else {
                set_radio(world, "BREACHER: Taladro termico perforando... el ruido atrae guardias!");
            }
        }
    } else if (agent->role == ROLE_GHOST) {
        Vec2 emitter = {
            agent->pos.x + cosf(agent->facing_angle) * 72.0f,
            agent->pos.y + sinf(agent->facing_angle) * 72.0f
        };
        emitter = map_resolve_collision(&world->map, emitter, 8.0f);
        agent->ability_cooldown = agent->ability_max_cd;
        emit_sound_attract(world, emitter, 300.0f, false, true);
        world->last_sfx = SFX_DECOY;
        set_radio(world, "GHOST: Emisor holosonico desplegado sin gastar granadas [F].");
    }
}

static void handle_interactions(WorldState *world, Agent *agent, bool interact_pressed, float dt) {
    if (interact_pressed) {
        int gx = (int)floorf(agent->pos.x / TILE_SIZE);
        int gy = (int)floorf(agent->pos.y / TILE_SIZE);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int nx = gx + dx;
                int ny = gy + dy;
                if (!map_in_bounds(&world->map, nx, ny)) continue;
                if (world->map.tiles[ny][nx] == TILE_DOOR_CLOSED) {
                    world->map.tiles[ny][nx] = TILE_DOOR_OPEN;
                    world->last_sfx = SFX_DOOR;
                } else if (world->map.tiles[ny][nx] == TILE_DOOR_OPEN) {
                    if (is_tile_occupied_by_entity(world, nx, ny)) {
                        set_radio(world, "EQUIPO: Despeja el marco antes de cerrar la puerta.");
                    } else {
                        world->map.tiles[ny][nx] = TILE_DOOR_CLOSED;
                        world->last_sfx = SFX_DOOR;
                    }
                }
            }
        }

        for (int l = 0; l < world->loot_count; ++l) {
            if (world->loot[l].collected) continue;
            float reach = agent->radius + 22.0f;
            if (vec2_dist_sq(agent->pos, world->loot[l].pos) <= reach * reach) {
                if (world->loot[l].glass_cased) {
                    if (agent->role == ROLE_HACKER) {
                        world->loot[l].glass_cased = false;
                        world->last_sfx = SFX_EMP;
                        set_radio(world, "HACKER: Vitrina laser desactivada! Pulsa [E] para tomar el Diamante.");
                    } else {
                        set_radio(world, "EQUIPO: Vitrina electrificada! Usa [2] Hacker con [E] o [Q].");
                    }
                    continue;
                }

                world->loot[l].collected = true;
                agent->carrying_loot = true;
                agent->carried_value += world->loot[l].value;
                if (world->loot[l].heavy && agent->role != ROLE_GHOST) {
                    agent->carrying_heavy = true;
                }
                world->total_cash += world->loot[l].value;
                world->last_sfx = SFX_LOOT;

                if (world->loot[l].type == LOOT_IMPERIAL_DIAMOND) {
                    set_radio(world, "EQUIPO: DIAMANTE IMPERIAL ASEGURADO! Escapen a SALIDA!");
                } else {
                    set_radio(world, "EQUIPO: Botin asegurado! Dirijanse al punto de extraccion.");
                }
            }
        }
    }

    float hack_mult = (agent->role == ROLE_HACKER) ? 1.65f : 0.60f;
    for (int i = 0; i < world->terminal_count; ++i) {
        Terminal *t = &world->terminals[i];
        if (t->hacked) continue;
        float reach = agent->radius + t->radius + 12.0f;
        if (vec2_dist_sq(agent->pos, t->pos) <= reach * reach) {
            t->hack_progress += (dt * hack_mult) / t->hack_duration;
            if (t->hack_progress >= 1.0f) {
                t->hack_progress = 1.0f;
                t->hacked = true;
                world->last_sfx = SFX_EMP;
                if (sim_all_terminals_hacked(world)) {
                    world->cctv_hacked = true;
                    set_radio(world, "HACKER: Red CCTV hackeada! Mapa revelado. Breacher [3], usa [Q] en boveda.");
                } else {
                    set_radio(world, "HACKER: Servidor comprometido! Falta hackear mas terminales SRV.");
                }
            }
        }
    }
}

void sim_step(WorldState *world, const InputCommand *raw_input, float dt) {
    world->last_sfx = SFX_NONE;

    if (world->mode == SIM_LOADING) {
        world->loading_timer += dt;
        if (world->loading_timer >= world->loading_duration) {
            sim_init_level(world, world->selected_level, world->seed);
        }
        return;
    }

    if (world->mode == SIM_MENU || world->mode == SIM_TUTORIAL ||
        world->mode == SIM_PLANNING || world->mode == SIM_VICTORY || world->mode == SIM_DEFEAT) {
        return;
    }

    InputCommand cmd = *raw_input;

    if (world->mode == SIM_REPLAY) {
        if (!replay_next_frame(&world->replay, &cmd)) {
            world->mode = SIM_PAUSED;
            return;
        }
    } else {
        if (cmd.toggle_pause) {
            world->mode = (world->mode == SIM_PAUSED) ? SIM_RUNNING : SIM_PAUSED;
        }
        if (world->mode == SIM_PAUSED) return;
        replay_record(&world->replay, &cmd);
    }

    if (world->radio_timer > 0.0f) world->radio_timer -= dt;

    for (int r = 0; r < MAX_RIPPLES; ++r) {
        if (world->ripples[r].alpha > 0.0f) {
            world->ripples[r].radius += 260.0f * dt;
            world->ripples[r].alpha  -= 1.15f * dt;
            if (world->ripples[r].alpha < 0.0f) world->ripples[r].alpha = 0.0f;
        }
    }

    if (cmd.active_agent < (uint8_t)world->agent_count) {
        world->active_agent_idx = cmd.active_agent;
    }

    if (cmd.toggle_follow) {
        world->squad_follow = !world->squad_follow;
        set_radio(world, world->squad_follow
                             ? "ESCUADRON: Formacion movil activada [X]. El equipo te sigue."
                             : "ESCUADRON: Manteniendo posicion [X].");
    }

    Agent *leader = &world->agents[world->active_agent_idx];

    for (int i = 0; i < world->agent_count; ++i) {
        Vec2 dir = {0.0f, 0.0f};
        if (i == (int)world->active_agent_idx) {
            dir = cmd.move_dir;
        } else if (world->squad_follow && !world->agents[i].extracted) {
            float dx = leader->pos.x - world->agents[i].pos.x;
            float dy = leader->pos.y - world->agents[i].pos.y;
            float dist_sq = dx * dx + dy * dy;
            float min_gap = 38.0f + (float)i * 10.0f;
            if (dist_sq > min_gap * min_gap) {
                Vec2 step_pt = map_find_next_step_astar(&world->map, world->agents[i].pos, leader->pos, true);
                dir = (Vec2){step_pt.x - world->agents[i].pos.x, step_pt.y - world->agents[i].pos.y};
            }
        }

        float base_speed = world->agents[i].speed;
        if (world->agents[i].carrying_heavy) {
            world->agents[i].speed *= 0.78f;
        }
        agent_update(&world->agents[i], &world->map, dir, dt);
        world->agents[i].speed = base_speed;
    }

    Agent *active = &world->agents[world->active_agent_idx];
    if (cmd.action_ability) {
        use_role_ability(world, active);
    }
    if (cmd.action_decoy) {
        throw_decoy(world, active);
    }
    handle_interactions(world, active, cmd.action_interact, dt);

    for (int c = 0; c < world->camera_count; ++c) {
        if (camera_update(&world->cameras[c], &world->map, world->agents, world->agent_count, dt)) {
            trigger_lockdown(world, "ALARMA: Camara de seguridad detecto intrusos!");
        }
    }

    for (int l = 0; l < world->laser_count; ++l) {
        if (laser_update(&world->lasers[l], world->agents, world->agent_count, dt)) {
            trigger_lockdown(world, "ALARMA: Barrera laser activada!");
        }
    }

    for (int i = 0; i < world->guard_count; ++i) {
        Guard *g = &world->guards[i];
        guard_update(g, &world->map, world->guards, world->guard_count,
                     world->agents, world->agent_count, (world->heat == HEAT_LOCKDOWN), dt);

        /* Si un guardia ve a un companero inconsciente en el piso, va a investigarlo */
        if (g->state == GUARD_PATROL) {
            for (int other = 0; other < world->guard_count; ++other) {
                if (i == other) continue;
                if (world->guards[other].state == GUARD_UNCONSCIOUS &&
                    guard_can_see_point(g, &world->map, world->guards[other].pos)) {
                    g->state = GUARD_SUSPICIOUS;
                    g->alert_meter = 0.70f;
                    g->last_known_pos = world->guards[other].pos;
                    set_radio(world, "ALERTA: Un guardia vio a un companero caido!");
                    break;
                }
            }
        }

        if (g->state == GUARD_ALERT) {
            trigger_lockdown(world, "ALARMA: Guardia dio aviso por radio!");
            for (int a = 0; a < world->agent_count; ++a) {
                if (world->agents[a].extracted) continue;
                float catch_dist = g->radius + world->agents[a].radius + 2.0f;
                if (vec2_dist_sq(g->pos, world->agents[a].pos) <= catch_dist * catch_dist) {
                    if (world->agents[a].role == ROLE_BREACHER && g->armored &&
                        world->agents[a].push_stun_timer <= 0.0f) {
                        world->agents[a].push_stun_timer = 1.5f;
                        g->last_known_pos.x += (g->pos.x >= world->agents[a].pos.x) ? 45.0f : -45.0f;
                        set_radio(world, "BREACHER: Choque blindado! Guardia desplazado brevemente.");
                        continue;
                    }
                    if (world->level_id == 0) {
                        world->agents[a].pos = (Vec2){2.2f * TILE_SIZE, 2.2f * TILE_SIZE};
                        g->state = GUARD_PATROL;
                        g->alert_meter = 0.0f;
                        set_radio(world, "ENTRENAMIENTO: Te detectaron! Reposicionado en el inicio.");
                    } else {
                        world->mode = SIM_DEFEAT;
                        world->last_sfx = SFX_ALARM;
                        return;
                    }
                }
            }
        }
    }

    if (world->heat == HEAT_LOCKDOWN) {
        world->swat_timer -= dt;
        if (world->swat_timer <= 0.0f) {
            world->swat_timer = 0.0f;
            if (world->level_id == 0) {
                world->heat = HEAT_GHOST;
                world->swat_timer = 180.0f;
            } else {
                world->mode = SIM_DEFEAT;
                return;
            }
        }
    }

    if (world->total_cash > 0) {
        for (int a = 0; a < world->agent_count; ++a) {
            int gx = (int)floorf(world->agents[a].pos.x / TILE_SIZE);
            int gy = (int)floorf(world->agents[a].pos.y / TILE_SIZE);
            if (map_in_bounds(&world->map, gx, gy) &&
                world->map.tiles[gy][gx] == TILE_EXTRACTION) {
                world->agents[a].extracted = true;
            }
        }

        bool all_extracted = true;
        for (int a = 0; a < world->agent_count; ++a) {
            if (!world->agents[a].extracted) {
                all_extracted = false;
                break;
            }
        }
        if (all_extracted) {
            world->mode = SIM_VICTORY;
            world->final_rank = compute_heist_rank(world);
            if (world->heat == HEAT_GHOST) {
                world->total_cash = (int)((float)world->total_cash * 1.25f);
            }
            world->career_cash += world->total_cash;
            world->last_sfx = SFX_VICTORY;
        }
    }

    world->tick++;
}