#ifndef CORE_SIMULATION_H
#define CORE_SIMULATION_H

#include "entity.h"
#include "map.h"
#include "replay.h"
#include "types.h"

typedef struct {
    Vec2  pos;
    float radius;
    float max_radius;
    float alpha;
    bool  is_emp;
} SoundRipple;

/* Eventos sonoros disparados en el ultimo step para que la capa UI los reproduzca */
typedef enum {
    SFX_NONE     = 0,
    SFX_DOOR     = 1,
    SFX_DECOY    = 2,
    SFX_EMP      = 3,
    SFX_TAKEDOWN = 4,
    SFX_DRILL    = 5,
    SFX_LOOT     = 6,
    SFX_ALARM    = 7,
    SFX_VICTORY  = 8
} SfxEvent;

typedef struct {
    uint32_t       tick;
    uint32_t       seed;
    SimMode        mode;
    HeistApproach  approach;
    EntryPoint     entry;
    HeatLevel      heat;
    float          swat_timer;
    float          vault_drill;
    bool           vault_opened;
    int            total_cash;
    int            decoys_left;
    uint8_t        active_agent_idx;
    char           radio_msg[112];
    float          radio_timer;
    SfxEvent       last_sfx;

    TileMap        map;
    Agent          agents[MAX_AGENTS];
    int            agent_count;

    Guard          guards[MAX_GUARDS];
    int            guard_count;

    SecurityCamera cameras[MAX_CAMERAS];
    int            camera_count;

    Terminal       terminals[MAX_TERMINALS];
    int            terminal_count;

    LootBag        loot[MAX_LOOT];
    int            loot_count;

    SoundRipple    ripples[MAX_RIPPLES];

    ReplayLog      replay;
} WorldState;

void sim_init_level_one(WorldState *world, uint32_t seed);
void sim_set_plan(WorldState *world, HeistApproach approach, EntryPoint entry);
void sim_begin_heist(WorldState *world);
void sim_step(WorldState *world, const InputCommand *raw_input, float dt);
void sim_enter_replay(WorldState *world);

#endif /* CORE_SIMULATION_H */