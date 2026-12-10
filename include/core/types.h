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
#define MAX_REPLAY_TICKS (FIXED_FPS * 600)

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
    HEAT_GHOST    = 0,
    HEAT_LOCKDOWN = 1
} HeatLevel;

typedef enum {
    APPROACH_GHOST = 0, /* Sigilo: cámaras reducidas, firewall pre-hackeado, SWAT en 30s */
    APPROACH_LOUD  = 1  /* Asalto coordinado: SWAT en 75s, taladro rápido, guardias veloces */
} HeistApproach;

typedef enum {
    ENTRY_WEST_ALLEY = 0, /* Acceso Oeste: cuarto aislado clásico */
    ENTRY_SOUTH_DUCT = 1  /* Conducto Sur: más cerca de la bóveda */
} EntryPoint;

typedef enum {
    SIM_PLANNING = 0, /* Mesa de planificación Blueprint previa al golpe */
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
    bool     toggle_pause;    /* [SPACE] Pausa táctica */
} InputCommand;

#endif /* CORE_TYPES_H */