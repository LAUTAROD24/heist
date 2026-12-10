#ifndef CORE_ENTITY_H
#define CORE_ENTITY_H

#include "map.h"
#include "types.h"

#define MAX_PATROL_POINTS 8

typedef struct {
    AgentRole role;
    Vec2      pos;
    float     facing_angle;
    float     radius;
    float     speed;
    float     ability_cooldown; /* Tiempo restante de enfriamiento */
    float     ability_max_cd;
    bool      active;
    bool      extracted;
    bool      carrying_loot;
} Agent;

typedef struct {
    Vec2  pos;
    float radius;
    float hack_progress;
    float hack_duration;
    bool  hacked;
} Terminal;

typedef struct {
    Vec2     pos;
    int      value;     /* Valor en dolares del botin */
    bool     collected;
} LootBag;

typedef struct {
    Vec2  pos;
    float base_angle;
    float sweep_arc;
    float sweep_speed;
    float current_angle;
    float vision_range;
    float vision_fov;
    float disabled_timer; /* > 0 si fue apagada por EMP del Hacker */
    bool  alerting;
} SecurityCamera;

typedef struct {
    Vec2       pos;
    float      facing_angle;
    float      radius;
    float      move_speed;
    float      vision_range;
    float      vision_fov;
    GuardState state;
    float      alert_meter;
    float      unconscious_timer;
    Vec2       last_known_pos;
    Vec2       waypoints[MAX_PATROL_POINTS];
    int        waypoint_count;
    int        current_waypoint;
} Guard;

void agent_init(Agent *agent, AgentRole role, Vec2 start_pos);
void terminal_init(Terminal *term, Vec2 pos, float duration);
void camera_init(SecurityCamera *cam, Vec2 pos, float base_angle, float sweep_arc);
void guard_init(Guard *guard, Vec2 start_pos, const Vec2 *waypoints, int waypoint_count);

void agent_update(Agent *agent, const TileMap *map, Vec2 move_dir, float dt);
bool camera_update(SecurityCamera *cam, const TileMap *map, const Agent *agents, int agent_count, float dt);
void guard_update(Guard *guard, const TileMap *map, Guard *all_guards, int guard_count,
                  const Agent *agents, int agent_count, bool global_lockdown, float dt);

bool guard_can_see_point(const Guard *guard, const TileMap *map, Vec2 target);
bool camera_can_see_point(const SecurityCamera *cam, const TileMap *map, Vec2 target);

#endif /* CORE_ENTITY_H */