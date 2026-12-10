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
#define MAX_TERMINALS    8
#define MAX_LOOT         8
#define MAX_REPLAY_TICKS (FIXED_FPS * 600) /* 10 minutos deterministas */

typedef struct {
    float x;
    float y;
} Vec2;

typedef enum {
    ROLE_INFILTRATOR = 0, /* Mastermind: rápido, takedown sigiloso [Q] */
    ROLE_HACKER      = 1, /* Tech: hackeo rápido, pulso EMP contra cámaras [Q] */
    ROLE_BREACHER    = 2  /* Especialista: taladro térmico para bóveda y cajas [Q] */
} AgentRole;

typedef enum {
    GUARD_PATROL      = 0,
    GUARD_SUSPICIOUS  = 1,
    GUARD_ALERT       = 2,
    GUARD_UNCONSCIOUS = 3
} GuardState;

typedef enum {
    HEAT_GHOST    = 0, /* Sin sospechas */
    HEAT_LOCKDOWN = 1  /* Alarma disparada: cuenta regresiva SWAT activa */
} HeatLevel;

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
    bool     action_interact; /* [E] Abrir/cerrar puertas o recoger botín */
    bool     action_ability;  /* [Q] Habilidad única de clase */
    bool     toggle_pause;    /* [SPACE] Pausa táctica */
} InputCommand;

#endif /* CORE_TYPES_H */