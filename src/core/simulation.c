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

static void trigger_lockdown(WorldState *world, const char *reason) {
    if (world->heat == HEAT_LOCKDOWN) return;
    world->heat = HEAT_LOCKDOWN;
    world->swat_timer = 45.0f;
    set_radio(world, reason);
}

void sim_init_level_one(WorldState *world, uint32_t seed) {
    ReplayLog saved_replay = world->replay;
    bool preserve_replay = (world->mode == SIM_REPLAY);

    memset(world, 0, sizeof(WorldState));
    world->seed       = seed;
    world->mode       = preserve_replay ? SIM_REPLAY : SIM_RUNNING;
    world->heat       = HEAT_GHOST;
    world->swat_timer = 45.0f;

    if (preserve_replay) {
        world->replay = saved_replay;
        replay_start_playback(&world->replay);
    } else {
        replay_init(&world->replay, seed);
    }

    /* Plano del Banco: 28x18 celdas (896x576 px) */
    map_init_default(&world->map, 28, 18);

    /* Punto de insercion seguro (Cuarto de acceso Oeste aislado por puerta) */
    for (int y = 1; y <= 8; ++y) world->map.tiles[y][4] = TILE_WALL;
    for (int x = 1; x <= 4; ++x) world->map.tiles[8][x] = TILE_WALL;
    world->map.tiles[4][4] = TILE_DOOR_CLOSED;

    /* Ala Oeste (Vestibulo y Seguridad) */
    for (int y = 2; y <= 14; ++y) world->map.tiles[y][9] = TILE_WALL;
    world->map.tiles[6][9]  = TILE_DOOR_CLOSED;
    world->map.tiles[12][9] = TILE_DOOR_CLOSED;

    /* Sala de Servidores (Centro-Norte) */
    for (int x = 13; x <= 19; ++x) world->map.tiles[6][x] = TILE_WALL;
    for (int y = 2; y <= 6; ++y)  world->map.tiles[y][13] = TILE_WALL;
    world->map.tiles[4][13] = TILE_DOOR_CLOSED;

    /* Boveda Principal Blindada completamente sellada en sus 4 lados */
    for (int x = 18; x <= 25; ++x) {
        world->map.tiles[9][x]  = TILE_WALL; /* Muro superior */
        world->map.tiles[15][x] = TILE_WALL; /* Muro inferior */
    }
    for (int y = 9; y <= 15; ++y) {
        world->map.tiles[y][18] = TILE_WALL; /* Muro izquierdo */
        world->map.tiles[y][25] = TILE_WALL; /* Muro derecho */
    }
    world->map.tiles[12][18] = TILE_VAULT_DOOR; /* Unico acceso: puerta blindada */

    /* Zona de Extraccion (Vehiculo de huida en el callejon Noreste) */
    world->map.tiles[2][25] = TILE_EXTRACTION;
    world->map.tiles[2][26] = TILE_EXTRACTION;
    world->map.tiles[3][25] = TILE_EXTRACTION;
    world->map.tiles[3][26] = TILE_EXTRACTION;

    /* Equipo de 3 Especialistas dentro del punto de insercion seguro */
    world->agent_count = 3;
    agent_init(&world->agents[0], ROLE_INFILTRATOR, (Vec2){2.2f * TILE_SIZE, 2.5f * TILE_SIZE});
    agent_init(&world->agents[1], ROLE_HACKER,      (Vec2){2.2f * TILE_SIZE, 4.5f * TILE_SIZE});
    agent_init(&world->agents[2], ROLE_BREACHER,    (Vec2){2.2f * TILE_SIZE, 6.5f * TILE_SIZE});

    /* Terminal de Firewall en Sala de Servidores */
    world->terminal_count = 1;
    terminal_init(&world->terminals[0], (Vec2){16.8f * TILE_SIZE, 3.5f * TILE_SIZE}, 2.5f);

    /* Botin dentro de la Boveda ($2.5M en lingotes y efectivo) */
    world->loot_count = 3;
    world->loot[0] = (LootBag){(Vec2){21.0f * TILE_SIZE, 11.2f * TILE_SIZE}, 1000000, false};
    world->loot[1] = (LootBag){(Vec2){23.2f * TILE_SIZE, 12.5f * TILE_SIZE}, 850000,  false};
    world->loot[2] = (LootBag){(Vec2){21.0f * TILE_SIZE, 13.8f * TILE_SIZE}, 650000,  false};

    /* Camaras de Seguridad */
    world->camera_count = 2;
    camera_init(&world->cameras[0], (Vec2){12.3f * TILE_SIZE, 1.3f * TILE_SIZE}, 1.57f, 1.3f);
    camera_init(&world->cameras[1], (Vec2){17.5f * TILE_SIZE, 8.5f * TILE_SIZE}, 3.14f, 1.2f);

    /* Guardias con patrullas coordinadas fuera del spawn */
    world->guard_count = 3;
    Vec2 wp1[2] = {{6.5f * TILE_SIZE, 13.5f * TILE_SIZE}, {6.5f * TILE_SIZE, 3.0f * TILE_SIZE}};
    guard_init(&world->guards[0], wp1[0], wp1, 2);

    Vec2 wp2[2] = {{11.5f * TILE_SIZE, 8.0f * TILE_SIZE}, {16.0f * TILE_SIZE, 14.0f * TILE_SIZE}};
    guard_init(&world->guards[1], wp2[0], wp2, 2);

    Vec2 wp3[2] = {{21.5f * TILE_SIZE, 3.5f * TILE_SIZE}, {21.5f * TILE_SIZE, 7.5f * TILE_SIZE}};
    guard_init(&world->guards[2], wp3[0], wp3, 2);

    set_radio(world, "MASTERMIND: Equipo a cubierto en el acceso Oeste. Esperen ventana y entren.");
}

void sim_enter_replay(WorldState *world) {
    if (world->replay.total_ticks == 0) return;
    world->mode = SIM_REPLAY;
    sim_init_level_one(world, world->replay.seed);
}

static void use_role_ability(WorldState *world, Agent *agent) {
    if (agent->ability_cooldown > 0.0f) return;

    if (agent->role == ROLE_INFILTRATOR) {
        for (int i = 0; i < world->guard_count; ++i) {
            Guard *g = &world->guards[i];
            if (g->state == GUARD_UNCONSCIOUS || g->state == GUARD_ALERT) continue;
            float reach = agent->radius + g->radius + 18.0f;
            if (vec2_dist_sq(agent->pos, g->pos) <= reach * reach) {
                g->state = GUARD_UNCONSCIOUS;
                g->unconscious_timer = 35.0f;
                g->alert_meter = 0.0f;
                agent->ability_cooldown = agent->ability_max_cd;
                set_radio(world, "INFILTRATOR: Guardia neutralizado en silencio. Escondan el cuerpo.");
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
        if (hit_any) {
            agent->ability_cooldown = agent->ability_max_cd;
            set_radio(world, "HACKER: Pulso EMP activo. Camaras en bucle por 14 segundos.");
        }
    } else if (agent->role == ROLE_BREACHER) {
        Vec2 vault_pos = {18.5f * TILE_SIZE, 12.5f * TILE_SIZE};
        if (vec2_dist_sq(agent->pos, vault_pos) <= 52.0f * 52.0f && !world->vault_opened) {
            if (!world->terminals[0].hacked) {
                set_radio(world, "BREACHER: El sello magnetico sigue activo! El Hacker debe tirar el firewall.");
                return;
            }
            world->vault_drill += 0.28f;
            agent->ability_cooldown = agent->ability_max_cd;
            for (int i = 0; i < world->guard_count; ++i) {
                Guard *g = &world->guards[i];
                if (g->state == GUARD_PATROL && vec2_dist_sq(g->pos, vault_pos) <= 320.0f * 320.0f) {
                    g->state = GUARD_SUSPICIOUS;
                    g->alert_meter = 0.55f;
                    g->last_known_pos = vault_pos;
                }
            }
            if (world->vault_drill >= 1.0f) {
                world->vault_drill = 1.0f;
                world->vault_opened = true;
                world->map.tiles[12][18] = TILE_DOOR_OPEN;
                set_radio(world, "BREACHER: Boveda abierta! Agarren los lingotes y corran a la extraccion.");
            } else {
                set_radio(world, "BREACHER: Taladro termico perforando blindaje... cubran el pasillo!");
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
                } else if (world->map.tiles[ny][nx] == TILE_DOOR_OPEN) {
                    world->map.tiles[ny][nx] = TILE_DOOR_CLOSED;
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
                set_radio(world, "HACKER: Firewall de boveda desactivado. Breacher, usa [Q] en la boveda!");
            }
        }
    }
}

void sim_step(WorldState *world, const InputCommand *raw_input, float dt) {
    if (world->mode == SIM_VICTORY || world->mode == SIM_DEFEAT) return;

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
    handle_interactions(world, active, cmd.action_interact, dt);

    for (int c = 0; c < world->camera_count; ++c) {
        if (camera_update(&world->cameras[c], &world->map, world->agents, world->agent_count, dt)) {
            trigger_lockdown(world, "ALARMA: Camara de seguridad detecto intrusos! SWAT en 45s!");
        }
    }

    for (int i = 0; i < world->guard_count; ++i) {
        Guard *g = &world->guards[i];
        guard_update(g, &world->map, world->guards, world->guard_count,
                     world->agents, world->agent_count, (world->heat == HEAT_LOCKDOWN), dt);

        if (g->state == GUARD_ALERT) {
            trigger_lockdown(world, "ALARMA: Guardia dio aviso por radio! Llega el SWAT en 45s!");
            for (int a = 0; a < world->agent_count; ++a) {
                if (world->agents[a].extracted) continue;
                float catch_dist = g->radius + world->agents[a].radius + 2.0f;
                if (vec2_dist_sq(g->pos, world->agents[a].pos) <= catch_dist * catch_dist) {
                    world->mode = SIM_DEFEAT;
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
        }
    }

    world->tick++;
}