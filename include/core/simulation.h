#ifndef CORE_SIMULATION_H
#define CORE_SIMULATION_H

#include "entity.h"
#include "map.h"
#include "replay.h"
#include "types.h"

typedef struct {
    uint32_t  tick;
    uint32_t  seed;
    SimMode   mode;
    uint8_t   active_agent_idx;

    TileMap   map;
    Agent     agents[MAX_AGENTS];
    int       agent_count;

    Guard     guards[MAX_GUARDS];
    int       guard_count;

    Terminal  terminals[MAX_TERMINALS];
    int       terminal_count;

    ReplayLog replay;
} WorldState;

/* Carga el escenario inicial de prueba (Nivel 1 MVP) */
void sim_init_level_one(WorldState *world, uint32_t seed);

/* Avanza un paso fijo de simulación (dt) en modo normal o replay */
void sim_step(WorldState *world, const InputCommand *raw_input, float dt);

/* Reinicia el mundo con la misma semilla e inicia la reproducción del ReplayLog */
void sim_enter_replay(WorldState *world);

#endif /* CORE_SIMULATION_H */