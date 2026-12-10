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

bool sim_all_terminals_hacked(const WorldState *world) {
    for (int i = 0; i < world->terminal_count; ++i) {
        if (!world->terminals[i].hacked) return false;
    }
    return true;
}

static char compute_heist_rank(const WorldState *world) {
    float seconds = (float)world->tick * FIXED_DT;
    int score = 0;
    if (world->heat == HEAT_GHOST) score += 50;
    if (seconds < 55.0f) score += 30;
    else if (seconds < 90.0f) score += 15;
    if (world->takedowns_count >= 1) score += 20;

    if (score >= 85) return 'S';
    if (score >= 65) return 'A';
    if (score >= 40) return 'B';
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

static void emit_sound_attract(WorldState *world, Vec2 origin, float radius, bool is_emp) {
    spawn_ripple(world, origin, radius, is_emp);
    if (is_emp) return;

    for (int i = 0; i < world->guard_count; ++i) {
        Guard *g = &world->guards[i];
        if (g->state == GUARD_PATROL && vec2_dist_sq(g->pos, origin) <= radius * radius) {
            g->state = GUARD_SUSPICIOUS;
            g->alert_meter = 0.55f;
            g->last_known_pos = origin;
        }
    }
}

static void trigger_lockdown(WorldState *world, const char *reason) {
    if (world->heat == HEAT_LOCKDOWN) return;
    world->heat = HEAT_LOCKDOWN;
    world->swat_timer = (world->approach == APPROACH_LOUD) ? 75.0f : 30.0f;
    world->last_sfx = SFX_ALARM;
    set_radio(world, reason);
}

static void apply_plan_modifiers(WorldState *world) {
    if (world->entry == ENTRY_WEST_ALLEY) {
        world->agents[0].pos = (Vec2){2.2f * TILE_SIZE, 2.5f * TILE_SIZE};
        world->agents[1].pos = (Vec2){2.2f * TILE_SIZE, 4.5f * TILE_SIZE};
        world->agents[2].pos = (Vec2){2.2f * TILE_SIZE, 6.5f * TILE_SIZE};
    } else {
        world->agents[0].pos = (Vec2){11.8f * TILE_SIZE, 15.8f * TILE_SIZE};
        world->agents[1].pos = (Vec2){13.0f * TILE_SIZE, 15.8f * TILE_SIZE};
        world->agents[2].pos = (Vec2){14.2f * TILE_SIZE, 15.8f * TILE_SIZE};
    }

    if (world->approach == APPROACH_GHOST) {
        world->swat_timer = 30.0f;
        world->decoys_left = 4;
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
        world->decoys_left = 2;
        for (int a = 0; a < world->agent_count; ++a) {
            world->agents[a].ability_max_cd *= 0.70f;
        }
        for (int g = 0; g < world->guard_count; ++g) {
            world->guards[g].move_speed *= 1.18f;
        }
    }
}

static void build_level_one(WorldState *world) {
    /* Punto de insercion 1: Acceso Oeste */
    for (int y = 1; y <= 8; ++y) world->map.tiles[y][4] = TILE_WALL;
    for (int x = 1; x <= 4; ++x) world->map.tiles[8][x] = TILE_WALL;
    world->map.tiles[4][4] = TILE_DOOR_CLOSED;

    /* Ala Oeste */
    for (int y = 2; y <= 13; ++y) world->map.tiles[y][9] = TILE_WALL;
    world->map.tiles[6][9]  = TILE_DOOR_CLOSED;
    world->map.tiles[11][9] = TILE_DOOR_CLOSED;

    /* Punto de insercion 2: Conducto Sur */
    for (int x = 10; x <= 15; ++x) world->map.tiles[14][x] = TILE_WALL;
    world->map.tiles[15][10] = TILE_WALL;
    world->map.tiles[16][10] = TILE_WALL;
    world->map.tiles[15][15] = TILE_WALL;
    world->map.tiles[16][15] = TILE_WALL;
    world->map.tiles[14][12] = TILE_DOOR_CLOSED;

    /* Sala de Servidores */
    for (int x = 13; x <= 19; ++x) world->map.tiles[6][x] = TILE_WALL;
    for (int y = 2; y <= 6; ++y)  world->map.tiles[y][13] = TILE_WALL;
    world->map.tiles[4][13] = TILE_DOOR_CLOSED;

    /* Boveda Principal */
    for (int x = 18; x <= 25; ++x) {
        world->map.tiles[9][x]  = TILE_WALL;
        world->map.tiles[15][x] = TILE_WALL;
    }
    for (int y = 9; y <= 15; ++y) {
        world->map.tiles[y][18] = TILE_WALL;
        world->map.tiles[y][25] = TILE_WALL;
    }
    world->map.tiles[12][18] = TILE_VAULT_DOOR;

    /* Extraccion */
    world->map.tiles[2][25] = TILE_EXTRACTION;
    world->map.tiles[2][26] = TILE_EXTRACTION;
    world->map.tiles[3][25] = TILE_EXTRACTION;
    world->map.tiles[3][26] = TILE_EXTRACTION;

    world->terminal_count = 1;
    terminal_init(&world->terminals[0], (Vec2){16.8f * TILE_SIZE, 3.5f * TILE_SIZE}, 2.5f);

    world->loot_count = 3;
    world->loot[0] = (LootBag){(Vec2){21.0f * TILE_SIZE, 11.2f * TILE_SIZE}, 1000000, false};
    world->loot[1] = (LootBag){(Vec2){23.2f * TILE_SIZE, 12.5f * TILE_SIZE}, 850000,  false};
    world->loot[2] = (LootBag){(Vec2){21.0f * TILE_SIZE, 13.8f * TILE_SIZE}, 650000,  false};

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
    /* Golpe 2: La Reserva Federal (Doble Servidor + Laseres + Guardia Blindado) */
    for (int y = 1; y <= 8; ++y) world->map.tiles[y][4] = TILE_WALL;
    for (int x = 1; x <= 4; ++x) world->map.tiles[8][x] = TILE_WALL;
    world->map.tiles[4][4] = TILE_DOOR_CLOSED;

    /* Conducto Sur */
    for (int x = 10; x <= 15; ++x) world->map.tiles[14][x] = TILE_WALL;
    world->map.tiles[15][10] = TILE_WALL;
    world->map.tiles[16][10] = TILE_WALL;
    world->map.tiles[15][15] = TILE_WALL;
    world->map.tiles[16][15] = TILE_WALL;
    world->map.tiles[14][12] = TILE_DOOR_CLOSED;

    /* Muros centrales de contencion */
    for (int y = 2; y <= 11; ++y) world->map.tiles[y][8] = TILE_WALL;
    world->map.tiles[5][8]  = TILE_DOOR_CLOSED;
    world->map.tiles[10][8] = TILE_DOOR_CLOSED;

    /* Sala Servidor A (Norte) */
    for (int x = 12; x <= 17; ++x) world->map.tiles[5][x] = TILE_WALL;
    for (int y = 1; y <= 5; ++y)  world->map.tiles[y][12] = TILE_WALL;
    world->map.tiles[3][12] = TILE_DOOR_CLOSED;

    /* Sala Servidor B (Centro-Sur, recortada a x=15 para dejar pasillo de 2 celdas) */
    for (int x = 11; x <= 15; ++x) world->map.tiles[10][x] = TILE_WALL;
    world->map.tiles[11][11] = TILE_WALL;
    world->map.tiles[12][11] = TILE_WALL;
    world->map.tiles[11][15] = TILE_WALL;
    world->map.tiles[10][13] = TILE_DOOR_CLOSED;

    /* Boveda Federal Blindada */
    for (int x = 18; x <= 25; ++x) {
        world->map.tiles[9][x]  = TILE_WALL;
        world->map.tiles[15][x] = TILE_WALL;
    }
    for (int y = 9; y <= 15; ++y) {
        world->map.tiles[y][18] = TILE_WALL;
        world->map.tiles[y][25] = TILE_WALL;
    }
    world->map.tiles[12][18] = TILE_VAULT_DOOR;

    /* Extraccion */
    world->map.tiles[2][25] = TILE_EXTRACTION;
    world->map.tiles[2][26] = TILE_EXTRACTION;
    world->map.tiles[3][25] = TILE_EXTRACTION;
    world->map.tiles[3][26] = TILE_EXTRACTION;

    /* Dos terminales en serie */
    world->terminal_count = 2;
    terminal_init(&world->terminals[0], (Vec2){15.5f * TILE_SIZE, 2.8f * TILE_SIZE}, 2.4f);
    terminal_init(&world->terminals[1], (Vec2){13.2f * TILE_SIZE, 12.0f * TILE_SIZE}, 2.4f);

    /* Botin Reserva Federal ($5.2M) */
    world->loot_count = 3;
    world->loot[0] = (LootBag){(Vec2){21.0f * TILE_SIZE, 11.0f * TILE_SIZE}, 2200000, false};
    world->loot[1] = (LootBag){(Vec2){23.5f * TILE_SIZE, 12.5f * TILE_SIZE}, 1800000, false};
    world->loot[2] = (LootBag){(Vec2){21.0f * TILE_SIZE, 14.0f * TILE_SIZE}, 1200000, false};

    /* Camaras + Laseres */
    world->camera_count = 3;
    camera_init(&world->cameras[0], (Vec2){11.2f * TILE_SIZE, 1.3f * TILE_SIZE}, 1.57f, 1.4f);
    camera_init(&world->cameras[1], (Vec2){17.5f * TILE_SIZE, 8.2f * TILE_SIZE}, 3.14f, 1.3f);
    camera_init(&world->cameras[2], (Vec2){24.2f * TILE_SIZE, 5.2f * TILE_SIZE}, 2.35f, 1.2f);

    world->laser_count = 2;
    laser_init(&world->lasers[0], (Vec2){9.0f * TILE_SIZE, 7.5f * TILE_SIZE},
               (Vec2){17.8f * TILE_SIZE, 7.5f * TILE_SIZE}, 3.4f, 0.0f);
    laser_init(&world->lasers[1], (Vec2){19.0f * TILE_SIZE, 5.5f * TILE_SIZE},
               (Vec2){24.5f * TILE_SIZE, 5.5f * TILE_SIZE}, 3.4f, 1.7f);

    /* 4 Guardias, uno de ellos Blindado patrullando libremente frente a la boveda */
    world->guard_count = 4;
    Vec2 wp1[2] = {{6.2f * TILE_SIZE, 13.5f * TILE_SIZE}, {6.2f * TILE_SIZE, 2.5f * TILE_SIZE}};
    guard_init(&world->guards[0], wp1[0], wp1, 2);

    Vec2 wp2[2] = {{10.2f * TILE_SIZE, 6.2f * TILE_SIZE}, {16.5f * TILE_SIZE, 6.2f * TILE_SIZE}};
    guard_init(&world->guards[1], wp2[0], wp2, 2);

    Vec2 wp3[2] = {{16.8f * TILE_SIZE, 10.5f * TILE_SIZE}, {16.8f * TILE_SIZE, 15.5f * TILE_SIZE}};
    guard_init(&world->guards[2], wp3[0], wp3, 2);
    world->guards[2].armored = true; /* Blindado de elite */

    Vec2 wp4[2] = {{21.5f * TILE_SIZE, 3.0f * TILE_SIZE}, {21.5f * TILE_SIZE, 7.5f * TILE_SIZE}};
    guard_init(&world->guards[3], wp4[0], wp4, 2);
}

void sim_init_level(WorldState *world, int level_id, uint32_t seed) {
    ReplayLog saved_replay = world->replay;
    bool preserve_replay = (world->mode == SIM_REPLAY);
    int saved_career     = world->career_cash;
    int target_level     = preserve_replay ? saved_replay.level_id : level_id;
    if (target_level < 1 || target_level > 2) target_level = 1;

    HeistApproach prev_approach = preserve_replay ? saved_replay.approach : world->approach;
    EntryPoint    prev_entry    = preserve_replay ? saved_replay.entry    : world->entry;

    memset(world, 0, sizeof(WorldState));
    world->seed        = seed;
    world->level_id    = target_level;
    world->career_cash = saved_career;
    world->mode        = preserve_replay ? SIM_REPLAY : SIM_PLANNING;
    world->approach    = prev_approach;
    world->entry       = prev_entry;
    world->heat        = HEAT_GHOST;
    world->decoys_left = 3;
    world->final_rank  = 'B';

    if (preserve_replay) {
        world->replay = saved_replay;
        replay_start_playback(&world->replay);
    } else {
        replay_init(&world->replay, seed);
    }

    map_init_default(&world->map, 28, 18);

    if (target_level == 1) {
        build_level_one(world);
    } else {
        build_level_two(world);
    }

    map_snapshot_initial(&world->map);

    world->agent_count = 3;
    agent_init(&world->agents[0], ROLE_INFILTRATOR, (Vec2){2.2f * TILE_SIZE, 2.5f * TILE_SIZE});
    agent_init(&world->agents[1], ROLE_HACKER,      (Vec2){2.2f * TILE_SIZE, 4.5f * TILE_SIZE});
    agent_init(&world->agents[2], ROLE_BREACHER,    (Vec2){2.2f * TILE_SIZE, 6.5f * TILE_SIZE});

    apply_plan_modifiers(world);
    if (target_level == 1) {
        set_radio(world, "GOLPE 1 - BANCO CENTRAL: Planifica el asalto y lanza el equipo.");
    } else {
        set_radio(world, "GOLPE 2 - RESERVA FEDERAL: Cuidado con los laseres y guardias blindados.");
    }
}

void sim_init_level_one(WorldState *world, uint32_t seed) {
    world->career_cash = 0;
    sim_init_level(world, 1, seed);
}

void sim_advance_next_level(WorldState *world) {
    int next = (world->level_id == 1) ? 2 : 1;
    world->mode = SIM_PLANNING;
    sim_init_level(world, next, world->seed + 101);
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
    if (world->approach == APPROACH_GHOST) {
        set_radio(world, "MASTERMIND: Modo Fantasma activo. Cierren puertas al pasar.");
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
    emit_sound_attract(world, target, 240.0f, false);
    world->last_sfx = SFX_DECOY;
    set_radio(world, "EQUIPO: Senuelo sonoro lanzado. Atrayendo patrullas cercanas.");
}

static void use_role_ability(WorldState *world, Agent *agent) {
    if (agent->ability_cooldown > 0.0f) return;

    if (agent->role == ROLE_INFILTRATOR) {
        for (int i = 0; i < world->guard_count; ++i) {
            Guard *g = &world->guards[i];
            if (g->state == GUARD_UNCONSCIOUS || g->state == GUARD_ALERT) continue;
            float reach = agent->radius + g->radius + 18.0f;
            if (vec2_dist_sq(agent->pos, g->pos) <= reach * reach) {
                if (g->armored) {
                    set_radio(world, "INFILTRATOR: Lleva casco blindado! Usa un senuelo [F] para distraerlo.");
                    return;
                }
                g->state = GUARD_UNCONSCIOUS;
                g->unconscious_timer = 35.0f;
                g->alert_meter = 0.0f;
                world->takedowns_count++;
                agent->ability_cooldown = agent->ability_max_cd;
                world->last_sfx = SFX_TAKEDOWN;
                set_radio(world, "INFILTRATOR: Guardia neutralizado en silencio.");
                return;
            }
        }
    } else if (agent->role == ROLE_HACKER) {
        bool hit_any = false;
        for (int c = 0; c < world->camera_count; ++c) {
            if (vec2_dist_sq(agent->pos, world->cameras[c].pos) <= 240.0f * 240.0f) {
                world->cameras[c].disabled_timer = 14.0f;
                hit_any = true;
            }
        }
        for (int l = 0; l < world->laser_count; ++l) {
            Vec2 mid = {
                (world->lasers[l].start.x + world->lasers[l].end.x) * 0.5f,
                (world->lasers[l].start.y + world->lasers[l].end.y) * 0.5f
            };
            if (vec2_dist_sq(agent->pos, mid) <= 260.0f * 260.0f) {
                world->lasers[l].disabled_timer = 14.0f;
                hit_any = true;
            }
        }
        if (hit_any) {
            agent->ability_cooldown = agent->ability_max_cd;
            emit_sound_attract(world, agent->pos, 240.0f, true);
            world->last_sfx = SFX_EMP;
            set_radio(world, "HACKER: Pulso EMP activo. Camaras y laseres anulados por 14s.");
        }
    } else if (agent->role == ROLE_BREACHER) {
        Vec2 vault_pos = {18.5f * TILE_SIZE, 12.5f * TILE_SIZE};
        if (vec2_dist_sq(agent->pos, vault_pos) <= 52.0f * 52.0f && !world->vault_opened) {
            if (!sim_all_terminals_hacked(world)) {
                set_radio(world, "BREACHER: El sello magnetico sigue activo! Hackeen todos los SRV primero.");
                return;
            }
            float drill_step = (world->approach == APPROACH_LOUD) ? 0.42f : 0.28f;
            world->vault_drill += drill_step;
            agent->ability_cooldown = agent->ability_max_cd;
            emit_sound_attract(world, vault_pos, 320.0f, false);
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
            float reach = agent->radius + 18.0f;
            if (vec2_dist_sq(agent->pos, world->loot[l].pos) <= reach * reach) {
                world->loot[l].collected = true;
                agent->carrying_loot = true;
                world->total_cash += world->loot[l].value;
                world->last_sfx = SFX_LOOT;
                set_radio(world, "EQUIPO: Botin asegurado! Dirijanse al punto de extraccion.");
            }
        }
    }

    float hack_mult = (agent->role == ROLE_HACKER) ? 1.6f : 0.55f;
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
                    set_radio(world, "HACKER: Todos los servidores hackeados! Breacher, usa [Q] en la boveda.");
                } else {
                    set_radio(world, "HACKER: Primer servidor caido! Falta hackear el segundo SRV.");
                }
            }
        }
    }
}

void sim_step(WorldState *world, const InputCommand *raw_input, float dt) {
    world->last_sfx = SFX_NONE;
    if (world->mode == SIM_PLANNING || world->mode == SIM_VICTORY || world->mode == SIM_DEFEAT) return;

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

    for (int i = 0; i < world->agent_count; ++i) {
        Vec2 dir = (i == (int)world->active_agent_idx) ? cmd.move_dir : (Vec2){0.0f, 0.0f};
        agent_update(&world->agents[i], &world->map, dir, dt);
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

        if (g->state == GUARD_ALERT) {
            trigger_lockdown(world, "ALARMA: Guardia dio aviso por radio!");
            for (int a = 0; a < world->agent_count; ++a) {
                if (world->agents[a].extracted) continue;
                float catch_dist = g->radius + world->agents[a].radius + 2.0f;
                if (vec2_dist_sq(g->pos, world->agents[a].pos) <= catch_dist * catch_dist) {
                    world->mode = SIM_DEFEAT;
                    world->last_sfx = SFX_ALARM;
                    return;
                }
            }
        }
    }

    if (world->heat == HEAT_LOCKDOWN) {
        world->swat_timer -= dt;
        if (world->swat_timer <= 0.0f) {
            world->swat_timer = 0.0f;
            world->mode = SIM_DEFEAT;
            return;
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