#ifndef CORE_TYPES_H
#define CORE_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define MAP_MAX_WIDTH 32
#define MAP_MAX_HEIGHT 22
#define TILE_SIZE 32.0f
#define FIXED_DT (1.0f / 60.0f)
#define MAX_REPLAY_TICKS 7200
#define MAX_RIPPLES 16

typedef struct {
    float x;
    float y;
} Vec2;

typedef enum {
    ROLE_INFILTRATOR = 0, /* Mastermind */
    ROLE_HACKER      = 1, /* Hacker */
    ROLE_BREACHER    = 2, /* Breacher */
    ROLE_GHOST       = 3  /* Ghost / Logistics */
} AgentRole;

typedef enum {
    SIM_MENU     = 0,
    SIM_TUTORIAL = 1,
    SIM_LOADING  = 2,
    SIM_PLANNING = 3,
    SIM_RUNNING  = 4,
    SIM_PAUSED   = 5,
    SIM_VICTORY  = 6,
    SIM_DEFEAT   = 7,
    SIM_REPLAY   = 8
} SimMode;

typedef enum {
    HEAT_GHOST    = 0,
    HEAT_LOCKDOWN = 1
} HeatState;

typedef enum {
    GUARD_PATROL      = 0,
    GUARD_SUSPICIOUS  = 1,
    GUARD_ALERT       = 2,
    GUARD_UNCONSCIOUS = 3
} GuardState;

typedef enum {
    APPROACH_GHOST = 0,
    APPROACH_LOUD  = 1
} HeistApproach;

typedef enum {
    ENTRY_WEST_ALLEY  = 0,
    ENTRY_SOUTH_DUCT  = 1
} EntryPoint;

typedef enum {
    LOOT_CASH_PACK        = 0,
    LOOT_GOLD_BARS        = 1,
    LOOT_PAINTING         = 2,
    LOOT_IMPERIAL_DIAMOND = 3
} LootType;

typedef enum {
    UPGRADE_PLASMA_DRILL   = 0,
    UPGRADE_EXTENDED_EMP   = 1,
    UPGRADE_EXTRA_DECOYS   = 2,
    UPGRADE_STEALTH_BOOTS  = 3,
    UPGRADE_COUNT          = 4
} UpgradeId;

typedef enum {
    SFX_NONE     = 0,
    SFX_DOOR     = 1,
    SFX_TAKEDOWN = 2,
    SFX_EMP      = 3,
    SFX_DRILL    = 4,
    SFX_DECOY    = 5,
    SFX_LOOT     = 6,
    SFX_ALARM    = 7,
    SFX_VICTORY  = 8
} SfxEvent;

typedef struct {
    Vec2  pos;
    float radius;
    float max_radius;
    float alpha;
    bool  is_emp;
} SoundRipple;

typedef struct {
    Vec2    move_dir;
    uint8_t active_agent;
    bool    action_interact;
    bool    action_ability;
    bool    action_decoy;
    bool    toggle_follow;
    bool    toggle_pause;
} InputCommand;

#endif /* CORE_TYPES_H */