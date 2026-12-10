#ifndef CORE_SIMULATION_H
#define CORE_SIMULATION_H

#include "entity.h"
#include "map.h"
#include "replay.h"
#include "types.h"

#define MAX_AGENTS    4
#define MAX_GUARDS    6
#define MAX_CAMERAS   5
#define MAX_LASERS    4
#define MAX_TERMINALS 3
#define MAX_LOOT      6

typedef struct {
    uint32_t       seed;
    int            level_id;       /* 0: Entrenamiento (Facil), 1..3: Golpes */
    int            selected_level; /* Nivel elegido en el menu principal */
    SimMode        mode;
    HeistApproach  approach;
    EntryPoint     entry;
    HeatState      heat;
    float          swat_timer;
    float          loading_timer;
    float          loading_duration;
    uint8_t        agent_skins[MAX_AGENTS];
    uint8_t        tutorial_agent_idx;
    bool           upgrades[UPGRADE_COUNT];
    bool           squad_follow;
    bool           cctv_hacked;
    uint32_t       tick;
    uint8_t        active_agent_idx;
    int            decoys_left;
    float          vault_drill;
    bool           vault_opened;
    int            total_cash;
    int            career_cash;
    int            takedowns_count;
    char           final_rank;
    float          radio_timer;
    char           radio_msg[128];
    SfxEvent       last_sfx;

    TileMap        map;
    Agent          agents[MAX_AGENTS];
    int            agent_count;
    Guard          guards[MAX_GUARDS];
    int            guard_count;
    SecurityCamera cameras[MAX_CAMERAS];
    int            camera_count;
    SecurityLaser  lasers[MAX_LASERS];
    int            laser_count;
    Terminal       terminals[MAX_TERMINALS];
    int            terminal_count;
    LootBag        loot[MAX_LOOT];
    int            loot_count;
    SoundRipple    ripples[MAX_RIPPLES];
    ReplayLog      replay;
} WorldState;

void sim_init_level_one(WorldState *world, uint32_t seed);
void sim_init_level(WorldState *world, int level_id, uint32_t seed);
void sim_select_level(WorldState *world, int level_id);
void sim_open_menu(WorldState *world);
void sim_open_tutorial(WorldState *world);
void sim_start_loading(WorldState *world, int level_id);
void sim_cycle_agent_skin(WorldState *world, uint8_t agent_idx);
bool sim_buy_upgrade(WorldState *world, UpgradeId id);
int  sim_upgrade_cost(UpgradeId id);
void sim_advance_next_level(WorldState *world);
void sim_set_plan(WorldState *world, HeistApproach approach, EntryPoint entry);
void sim_begin_heist(WorldState *world);
void sim_enter_replay(WorldState *world);
void sim_step(WorldState *world, const InputCommand *raw_input, float dt);
bool sim_all_terminals_hacked(const WorldState *world);
bool sim_is_point_visible_to_squad(const WorldState *world, Vec2 pt);
const char *sim_level_title(int level_id);
const char *sim_level_difficulty(int level_id);
int sim_level_payout(int level_id);
const char *sim_loot_name(LootType type);

#endif /* CORE_SIMULATION_H */