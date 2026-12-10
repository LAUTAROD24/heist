#ifndef CORE_ENTITY_H
#define CORE_ENTITY_H

#include "map.h"
#include "types.h"

#define MAX_PATROL_POINTS 8

typedef struct {
    AgentRole role;
    uint8_t   skin_id;      /* 0 o 1 por especialista */
    Vec2      pos;
    float     facing_angle;
    float     walk_cycle;
    float     speed;
    float     radius;
    float     ability_cooldown;
    float     ability_max_cd;
    float     push_stun_timer; /* Para Breacher al atravesar blindados */
    bool      active;
    bool      extracted;
    bool      carrying_loot;
    bool      carrying_heavy;
    int       carried_value;
} Agent;

typedef struct {
    Vec2       pos;
    float      facing_angle;
    float      walk_cycle;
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
    bool       armored;
} Guard;

typedef struct {
    Vec2  pos;
    float base_angle;
    float sweep_arc;
    float sweep_speed;
    float current_angle;
    float vision_range;
    float vision_fov;
    float disabled_timer;
    bool  alerting;
} SecurityCamera;

typedef struct {
    Vec2  start;
    Vec2  end;
    float cycle_period;
    float cycle_timer;
    float disabled_timer;
    bool  active;
} SecurityLaser;

typedef struct {
    Vec2  pos;
    float radius;
    float hack_progress;
    float hack_duration;
    bool  hacked;
} Terminal;

typedef struct {
    Vec2     pos;
    int      value;
    LootType type;
    bool     heavy;
    bool     glass_cased;
    bool     collected;
} LootBag;

void agent_init(Agent *agent, AgentRole role, uint8_t skin_id, Vec2 start_pos);
void agent_update(Agent *agent, const TileMap *map, Vec2 move_dir, float dt);

void guard_init(Guard *guard, Vec2 start_pos, const Vec2 *waypoints, int waypoint_count);
bool guard_can_see_point(const Guard *guard, const TileMap *map, Vec2 target);
void guard_update(Guard *guard, const TileMap *map, Guard *all_guards, int guard_count,
                  const Agent *agents, int agent_count, bool global_lockdown, float dt);

void camera_init(SecurityCamera *cam, Vec2 pos, float base_angle, float sweep_arc);
bool camera_can_see_point(const SecurityCamera *cam, const TileMap *map, Vec2 target);
bool camera_update(SecurityCamera *cam, const TileMap *map, const Agent *agents, int agent_count, float dt);

void laser_init(SecurityLaser *laser, Vec2 start, Vec2 end, float period, float phase_offset);
bool laser_update(SecurityLaser *laser, const Agent *agents, int agent_count, float dt);

void terminal_init(Terminal *term, Vec2 pos, float duration);

#endif /* CORE_ENTITY_H */