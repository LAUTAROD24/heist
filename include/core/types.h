#ifndef CORE_TYPES_H
#define CORE_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define FIXED_FPS        60
#define FIXED_DT         (1.0f / (float)FIXED_FPS)
#define TILE_SIZE        32.0f

#define MAP_MAX_WIDTH    64
#define MAP_MAX_HEIGHT   64
#define MAX_AGENTS       3
#define MAX_GUARDS       16
#define MAX_CAMERAS      12
#define MAX_LASERS       12
#define MAX_TERMINALS    8
#define MAX_LOOT         8
#define MAX_RIPPLES      16
#define MAX_REPLAY_TICKS (FIXED_FPS * 600)

typedef struct {
    float x;
    float y;
} Vec2;

typedef enum {
    ROLE_INFILTRATOR = 0, /* Mastermind: rápido, takedown sigiloso [Q] */
    ROLE_HACKER      = 1, /* Tech: hackeo rápido, pulso EMP contra cámaras y láseres [Q] */
    ROLE_BREACHER    = 2  /* Especialista: taladro térmico para bóveda [Q] */
} AgentRole;

typedef enum {
    GUARD_PATROL      = 0,
    GUARD_SUSPICIOUS  = 1,
    GUARD_ALERT       = 2,
    GUARD_UNCONSCIOUS = 3
} GuardState;

typedef enum {
    HEAT_GHOST    = 0,
    HEAT_LOCKDOWN = 1
} HeatLevel;

typedef enum {
    APPROACH_GHOST = 0,
    APPROACH_LOUD  = 1
} HeistApproach;

typedef enum {
    ENTRY_WEST_ALLEY = 0,
    ENTRY_SOUTH_DUCT = 1
} EntryPoint;

typedef enum {
    SIM_PLANNING = 0,
    SIM_RUNNING  = 1,
    SIM_PAUSED   = 2,
    SIM_REPLAY   = 3,
    SIM_VICTORY  = 4,
    SIM_DEFEAT   = 5
} SimMode;

typedef struct {
    uint32_t tick;
    uint8_t  active_agent;
    Vec2     move_dir;
    bool     action_interact; /* [E] Puerta / Botín */
    bool     action_ability;  /* [Q] Habilidad de rol */
    bool     action_decoy;    /* [F] Lanzar señuelo sonoro */
    bool     toggle_pause;    /* [SPACE] Pausa táctica */
} InputCommand;

#endif /* CORE_TYPES_H */