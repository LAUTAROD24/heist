#include "core/simulation.h"
#include <math.h>
#include <string.h>

static float vec2_dist_sq(Vec2 a, Vec2 b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

void sim_init_level_one(WorldState *world, uint32_t seed) {
    ReplayLog saved_replay = world->replay;
    bool preserve_replay = (world->mode == SIM_REPLAY);

    memset(world, 0, sizeof(WorldState));
    world->seed = seed;
    world->mode = preserve_replay ? SIM_REPLAY : SIM_RUNNING;

    if (preserve_replay) {
        world->replay = saved_replay;
        replay_start_playback(&world->replay);
    } else {
        replay_init(&world->replay, seed);
    }

    /* Mapa de 24x16 celdas (768x512 px) */
    map_init_default(&world->map, 24, 16);

    /* Muros interiores creando pasillos y sala de servidores */
    for (int y = 3; y <= 11; ++y) world->map.tiles[y][7] = TILE_WALL;
    world->map.tiles[7][7] = TILE_DOOR_CLOSED;

    for (int x = 12; x <= 19; ++x) world->map.tiles[5][x] = TILE_WALL;
    for (int y = 5; y <= 11; ++y) world->map.tiles[y][12] = TILE_WALL;
    world->map.tiles[8][12] = TILE_DOOR_CLOSED;

    /* Zona de extracción en esquina superior derecha */
    world->map.tiles[2][21] = TILE_EXTRACTION;
    world->map.tiles[2][22] = TILE_EXTRACTION;

    /* Agentes iniciales */
    world->agent_count = 2;
    agent_init(&world->agents[0], ROLE_INFILTRATOR, (Vec2){2.5f * TILE_SIZE, 2.5f * TILE_SIZE});
    agent_init(&world->agents[1], ROLE_HACKER,      (Vec2){2.5f * TILE_SIZE, 4.0f * TILE_SIZE});

    /* Terminal objetivo dentro de la sala de servidores */
    world->terminal_count = 1;
    terminal_init(&world->terminals[0], (Vec2){16.5f * TILE_SIZE, 8.5f * TILE_SIZE}, 2.5f);

    /* Guardias con rutas de patrulla */
    world->guard_count = 2;
    Vec2 wp1[2] = {
        {10.0f * TILE_SIZE, 3.0f * TILE_SIZE},
        {10.0f * TILE_SIZE, 13.0f * TILE_SIZE}
    };
    guard_init(&world->guards[0], wp1[0], wp1, 2);

    Vec2 wp2[2] = {
        {15.0f * TILE_SIZE, 12.0f * TILE_SIZE},
        {20.0f * TILE_SIZE, 12.0f * TILE_SIZE}
    };
    guard_init(&world->guards[1], wp2[0], wp2, 2);
}

void sim_enter_replay(WorldState *world) {
    if (world->replay.total_ticks == 0) return;
    world->mode = SIM_REPLAY;
    sim_init_level_one(world, world->replay.seed);
}

static void handle_interactions(WorldState *world, Agent *agent, bool interact_pressed, float dt) {
    /* Apertura/cierre de puertas adyacentes */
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
    }

    /* Hackeo continuo de terminales cercanas (Hacker es el doble de rápido) */
    float hack_mult = (agent->role == ROLE_HACKER) ? 1.5f : 0.65f;
    for (int i = 0; i < world->terminal_count; ++i) {
        Terminal *t = &world->terminals[i];
        if (t->hacked) continue;
        float reach = agent->radius + t->radius + 10.0f;
        if (vec2_dist_sq(agent->pos, t->pos) <= reach * reach) {
            t->hack_progress += (dt * hack_mult) / t->hack_duration;
            if (t->hack_progress >= 1.0f) {
                t->hack_progress = 1.0f;
                t->hacked = true;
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

    if (cmd.active_agent < (uint8_t)world->agent_count) {
        world->active_agent_idx = cmd.active_agent;
    }

    /* Actualizar agente activo */
    Agent *active = &world->agents[world->active_agent_idx];
    agent_update(active, &world->map, cmd.move_dir, dt);
    handle_interactions(world, active, cmd.action_interact, dt);

    /* Actualizar guardias y verificar captura */
    for (int i = 0; i < world->guard_count; ++i) {
        Guard *g = &world->guards[i];
        guard_update(g, &world->map, world->agents, world->agent_count, dt);

        if (g->state == GUARD_ALERT) {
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

    /* Verificar condición de victoria: todas las terminales hackeadas + agente en extracción */
    bool all_hacked = true;
    for (int i = 0; i < world->terminal_count; ++i) {
        if (!world->terminals[i].hacked) {
            all_hacked = false;
            break;
        }
    }

    if (all_hacked) {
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