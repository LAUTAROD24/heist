#ifndef CORE_TYPES_H
#define CORE_TYPES_H

#include <stdbool.h>
#include <stdint.h>

/* Constantes de simulación determinista */
#define FIXED_FPS        60
#define FIXED_DT         (1.0f / (float)FIXED_FPS)
#define MAX_AGENTS       2
#define MAX_GUARDS       16
#define MAX_TERMINALS    8
#define MAX_REPLAY_TICKS (FIXED_FPS * 60 * 5) /* Buffer para 5 minutos de partida */

/* Dimensiones de grilla base */
#define MAP_MAX_WIDTH    64
#define MAP_MAX_HEIGHT   64
#define TILE_SIZE        32.0f

typedef struct {
    float x;
    float y;
} Vec2;

typedef enum {
    ROLE_INFILTRATOR = 0,
    ROLE_HACKER      = 1
} AgentRole;

typedef enum {
    GUARD_PATROL     = 0,
    GUARD_SUSPICIOUS = 1,
    GUARD_ALERT      = 2
} GuardState;

typedef enum {
    SIM_RUNNING = 0,
    SIM_PAUSED  = 1,
    SIM_REPLAY  = 2,
    SIM_VICTORY = 3,
    SIM_DEFEAT  = 4
} SimMode;

typedef struct {
    uint32_t tick;
    uint8_t  active_agent;
    Vec2     move_dir;
    bool     action_interact;
    bool     toggle_pause;
} InputCommand;

#endif /* CORE_TYPES_H */