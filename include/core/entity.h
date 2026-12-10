#ifndef CORE_ENTITY_H
#define CORE_ENTITY_H

#include "map.h"
#include "types.h"

#define MAX_PATROL_POINTS 8

typedef struct {
    AgentRole role;
    Vec2      pos;
    float     radius;
    float     speed;
    bool      active;
    bool      extracted;
} Agent;

typedef struct {
    Vec2  pos;
    float radius;
    float hack_progress;   /* 0.0f a 1.0f */
    float hack_duration;   /* Segundos necesarios para completar el hackeo */
    bool  hacked;
} Terminal;

typedef struct {
    Vec2       pos;
    float      facing_angle;  /* Radianes */
    float      radius;
    float      move_speed;
    float      vision_range;
    float      vision_fov;    /* Apertura total del cono en radianes */
    GuardState state;
    float      alert_meter;   /* 0.0f (tranquilo) a 1.0f (alerta total) */
    Vec2       last_known_pos;
    Vec2       waypoints[MAX_PATROL_POINTS];
    int        waypoint_count;
    int        current_waypoint;
} Guard;

/* Inicialización de entidades */
void agent_init(Agent *agent, AgentRole role, Vec2 start_pos);
void terminal_init(Terminal *term, Vec2 pos, float duration);
void guard_init(Guard *guard, Vec2 start_pos, const Vec2 *waypoints, int waypoint_count);

/* Actualización por paso fijo (dt) */
void agent_update(Agent *agent, const TileMap *map, Vec2 move_dir, float dt);
void guard_update(Guard *guard, const TileMap *map, const Agent *agents, int agent_count, float dt);

/* Comprueba si un punto está dentro del cono de visión y sin muros intermedios */
bool guard_can_see_point(const Guard *guard, const TileMap *map, Vec2 target);

#endif /* CORE_ENTITY_H */