#include "core/entity.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float wrap_angle(float angle) {
    while (angle > (float)M_PI)  angle -= 2.0f * (float)M_PI;
    while (angle < -(float)M_PI) angle += 2.0f * (float)M_PI;
    return angle;
}

static float move_towards_angle(float current, float target, float max_delta) {
    float diff = wrap_angle(target - current);
    if (fabsf(diff) <= max_delta) return target;
    return wrap_angle(current + (diff > 0.0f ? max_delta : -max_delta));
}

void agent_init(Agent *agent, AgentRole role, uint8_t skin_id, Vec2 start_pos) {
    agent->role            = role;
    agent->skin_id         = (skin_id <= 1) ? skin_id : 0;
    agent->pos             = start_pos;
    agent->facing_angle    = 0.0f;
    agent->walk_cycle      = 0.0f;
    agent->radius          = 10.5f;
    agent->ability_cooldown = 0.0f;
    agent->push_stun_timer = 0.0f;
    agent->active          = true;
    agent->extracted       = false;
    agent->carrying_loot   = false;

    if (role == ROLE_INFILTRATOR) {
        agent->speed          = 154.0f;
        agent->ability_max_cd = 2.8f;
    } else if (role == ROLE_HACKER) {
        agent->speed          = 126.0f;
        agent->ability_max_cd = 5.5f;
    } else if (role == ROLE_BREACHER) {
        agent->speed          = 114.0f;
        agent->ability_max_cd = 1.4f;
    } else {
        agent->speed          = 146.0f;
        agent->ability_max_cd = 4.5f;
    }
}

void terminal_init(Terminal *term, Vec2 pos, float duration) {
    term->pos           = pos;
    term->radius        = 13.0f;
    term->hack_progress = 0.0f;
    term->hack_duration = (duration > 0.1f) ? duration : 2.5f;
    term->hacked        = false;
}

void camera_init(SecurityCamera *cam, Vec2 pos, float base_angle, float sweep_arc) {
    cam->pos            = pos;
    cam->base_angle     = base_angle;
    cam->sweep_arc      = sweep_arc;
    cam->sweep_speed    = 1.15f;
    cam->current_angle  = base_angle;
    cam->vision_range   = 165.0f;
    cam->vision_fov     = (float)M_PI / 3.5f;
    cam->disabled_timer = 0.0f;
    cam->alerting       = false;
}

void laser_init(SecurityLaser *laser, Vec2 start, Vec2 end, float period, float phase_offset) {
    laser->start          = start;
    laser->end            = end;
    laser->cycle_period   = (period > 0.2f) ? period : 3.2f;
    laser->cycle_timer    = phase_offset;
    laser->disabled_timer = 0.0f;
    laser->active         = true;
}

static float point_segment_dist_sq(Vec2 p, Vec2 a, Vec2 b) {
    float vx = b.x - a.x;
    float vy = b.y - a.y;
    float wx = p.x - a.x;
    float wy = p.y - a.y;
    float len_sq = vx * vx + vy * vy;
    float t = (len_sq > 0.0001f) ? ((wx * vx + wy * vy) / len_sq) : 0.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float proj_x = a.x + t * vx;
    float proj_y = a.y + t * vy;
    float dx = p.x - proj_x;
    float dy = p.y - proj_y;
    return dx * dx + dy * dy;
}

bool laser_update(SecurityLaser *laser, const Agent *agents, int agent_count, float dt) {
    if (laser->disabled_timer > 0.0f) {
        laser->disabled_timer -= dt;
        if (laser->disabled_timer < 0.0f) laser->disabled_timer = 0.0f;
        laser->active = false;
        return false;
    }

    laser->cycle_timer += dt;
    while (laser->cycle_timer >= laser->cycle_period) {
        laser->cycle_timer -= laser->cycle_period;
    }

    laser->active = (laser->cycle_timer < laser->cycle_period * 0.60f);
    if (!laser->active) return false;

    for (int i = 0; i < agent_count; ++i) {
        if (!agents[i].active || agents[i].extracted) continue;
        float r = agents[i].radius * 0.85f;
        if (point_segment_dist_sq(agents[i].pos, laser->start, laser->end) <= r * r) {
            return true;
        }
    }
    return false;
}

void guard_init(Guard *guard, Vec2 start_pos, const Vec2 *waypoints, int waypoint_count) {
    guard->pos               = start_pos;
    guard->facing_angle      = 0.0f;
    guard->walk_cycle        = 0.0f;
    guard->radius            = 11.5f;
    guard->move_speed        = 84.0f;
    guard->vision_range      = 168.0f;
    guard->vision_fov        = (float)M_PI / 3.0f;
    guard->state             = GUARD_PATROL;
    guard->alert_meter       = 0.0f;
    guard->unconscious_timer = 0.0f;
    guard->last_known_pos    = start_pos;
    guard->current_waypoint  = 0;
    guard->armored           = false;

    if (waypoint_count > MAX_PATROL_POINTS) waypoint_count = MAX_PATROL_POINTS;
    guard->waypoint_count = waypoint_count;
    for (int i = 0; i < waypoint_count; ++i) {
        guard->waypoints[i] = waypoints[i];
    }
}

void agent_update(Agent *agent, const TileMap *map, Vec2 move_dir, float dt) {
    if (agent->ability_cooldown > 0.0f) {
        agent->ability_cooldown -= dt;
        if (agent->ability_cooldown < 0.0f) agent->ability_cooldown = 0.0f;
    }
    if (agent->push_stun_timer > 0.0f) {
        agent->push_stun_timer -= dt;
        if (agent->push_stun_timer < 0.0f) agent->push_stun_timer = 0.0f;
    }

    if (!agent->active || agent->extracted) return;

    float len = sqrtf(move_dir.x * move_dir.x + move_dir.y * move_dir.y);
    if (len > 0.001f) {
        move_dir.x /= len;
        move_dir.y /= len;
        agent->facing_angle = atan2f(move_dir.y, move_dir.x);

        /* ROLE_GHOST carga botin sin penalizacion de velocidad */
        float loot_penalty = (agent->carrying_loot && agent->role != ROLE_GHOST) ? 0.88f : 1.0f;
        float spd = agent->speed * loot_penalty;

        agent->pos.x += move_dir.x * spd * dt;
        agent->pos.y += move_dir.y * spd * dt;
        agent->pos = map_resolve_collision(map, agent->pos, agent->radius);
        agent->walk_cycle += spd * dt * 0.14f;
    }
}

static bool point_in_cone(const TileMap *map, Vec2 origin, float facing, float range, float fov, Vec2 target) {
    float dx = target.x - origin.x;
    float dy = target.y - origin.y;
    float dist_sq = dx * dx + dy * dy;

    if (dist_sq > range * range) return false;

    float dist = sqrtf(dist_sq);
    if (dist <= 0.001f) return true;

    float dir_x = dx / dist;
    float dir_y = dy / dist;
    float dot = dir_x * cosf(facing) + dir_y * sinf(facing);
    if (dot < cosf(fov * 0.5f)) return false;

    return map_has_line_of_sight(map, origin, target);
}

bool guard_can_see_point(const Guard *guard, const TileMap *map, Vec2 target) {
    if (guard->state == GUARD_UNCONSCIOUS) return false;
    return point_in_cone(map, guard->pos, guard->facing_angle, guard->vision_range, guard->vision_fov, target);
}

bool camera_can_see_point(const SecurityCamera *cam, const TileMap *map, Vec2 target) {
    if (cam->disabled_timer > 0.0f) return false;
    return point_in_cone(map, cam->pos, cam->current_angle, cam->vision_range, cam->vision_fov, target);
}

bool camera_update(SecurityCamera *cam, const TileMap *map, const Agent *agents, int agent_count, float dt) {
    cam->alerting = false;
    if (cam->disabled_timer > 0.0f) {
        cam->disabled_timer -= dt;
        if (cam->disabled_timer < 0.0f) cam->disabled_timer = 0.0f;
        return false;
    }

    static float cam_clock = 0.0f;
    cam_clock += dt * 0.55f;
    cam->current_angle = wrap_angle(cam->base_angle + sinf(cam_clock * cam->sweep_speed) * (cam->sweep_arc * 0.5f));

    for (int i = 0; i < agent_count; ++i) {
        if (!agents[i].active || agents[i].extracted) continue;
        if (camera_can_see_point(cam, map, agents[i].pos)) {
            cam->alerting = true;
            return true;
        }
    }
    return false;
}

static void guard_steer_towards(Guard *guard, const TileMap *map, Vec2 final_target, float speed_mult, float dt) {
    Vec2 step_target = map_find_next_step_astar(map, guard->pos, final_target, false);
    float dx = step_target.x - guard->pos.x;
    float dy = step_target.y - guard->pos.y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist <= 1.0f) return;

    float target_angle = atan2f(dy, dx);
    guard->facing_angle = move_towards_angle(guard->facing_angle, target_angle, 6.0f * dt);

    float move_dist = guard->move_speed * speed_mult * dt;
    if (move_dist > dist) move_dist = dist;

    guard->pos.x += (dx / dist) * move_dist;
    guard->pos.y += (dy / dist) * move_dist;
    guard->pos = map_resolve_collision(map, guard->pos, guard->radius);
    guard->walk_cycle += move_dist * 0.14f;
}

void guard_update(Guard *guard, const TileMap *map, Guard *all_guards, int guard_count,
                  const Agent *agents, int agent_count, bool global_lockdown, float dt) {
    if (guard->state == GUARD_UNCONSCIOUS) {
        guard->unconscious_timer -= dt;
        if (guard->unconscious_timer <= 0.0f) {
            guard->unconscious_timer = 0.0f;
            guard->state = global_lockdown ? GUARD_ALERT : GUARD_SUSPICIOUS;
            guard->alert_meter = 0.7f;
        }
        return;
    }

    bool sees_threat = false;
    Vec2 threat_pos = guard->last_known_pos;
    float stealth_mult = 1.0f;

    for (int i = 0; i < agent_count; ++i) {
        if (!agents[i].active || agents[i].extracted) continue;
        if (guard_can_see_point(guard, map, agents[i].pos)) {
            sees_threat = true;
            threat_pos = agents[i].pos;
            /* ROLE_INFILTRATOR y ROLE_GHOST son mas discretos visualmente */
            if (agents[i].role == ROLE_INFILTRATOR) stealth_mult = 0.65f;
            else if (agents[i].role == ROLE_GHOST) stealth_mult = 0.78f;
            break;
        }
    }

    if (!sees_threat && all_guards != NULL) {
        for (int g = 0; g < guard_count; ++g) {
            if (&all_guards[g] == guard) continue;
            if (all_guards[g].state == GUARD_UNCONSCIOUS &&
                guard_can_see_point(guard, map, all_guards[g].pos)) {
                sees_threat = true;
                threat_pos = all_guards[g].pos;
                guard->alert_meter = 1.0f;
                guard->state = GUARD_ALERT;
                break;
            }
        }
    }

    if (!sees_threat && guard->state == GUARD_PATROL) {
        int gx = (int)floorf(guard->pos.x / TILE_SIZE);
        int gy = (int)floorf(guard->pos.y / TILE_SIZE);
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                int nx = gx + dx, ny = gy + dy;
                if (!map_in_bounds(map, nx, ny)) continue;
                if (map->initial_tiles[ny][nx] == TILE_DOOR_CLOSED &&
                    map->tiles[ny][nx] == TILE_DOOR_OPEN) {
                    Vec2 door_pt = {(nx + 0.5f) * TILE_SIZE, (ny + 0.5f) * TILE_SIZE};
                    if (guard_can_see_point(guard, map, door_pt)) {
                        guard->state = GUARD_SUSPICIOUS;
                        guard->alert_meter = 0.45f;
                        guard->last_known_pos = door_pt;
                    }
                }
            }
        }
    }

    if (sees_threat) {
        guard->last_known_pos = threat_pos;
        guard->alert_meter += 1.75f * stealth_mult * dt;
        if (guard->alert_meter >= 1.0f) {
            guard->alert_meter = 1.0f;
            guard->state = GUARD_ALERT;
        } else if (guard->state == GUARD_PATROL) {
            guard->state = GUARD_SUSPICIOUS;
        }
    } else if (global_lockdown) {
        guard->state = GUARD_ALERT;
        guard->alert_meter = 1.0f;
        float best_d2 = 1e12f;
        for (int i = 0; i < agent_count; ++i) {
            if (!agents[i].active || agents[i].extracted) continue;
            float dx = agents[i].pos.x - guard->pos.x;
            float dy = agents[i].pos.y - guard->pos.y;
            float d2 = dx * dx + dy * dy;
            if (d2 < best_d2) {
                best_d2 = d2;
                guard->last_known_pos = agents[i].pos;
            }
        }
    } else {
        guard->alert_meter -= 0.28f * dt;
        if (guard->alert_meter <= 0.0f) {
            guard->alert_meter = 0.0f;
            guard->state = GUARD_PATROL;
        } else if (guard->state == GUARD_ALERT && guard->alert_meter < 0.65f) {
            guard->state = GUARD_SUSPICIOUS;
        }
    }

    switch (guard->state) {
        case GUARD_PATROL:
            if (guard->waypoint_count > 0) {
                Vec2 wp = guard->waypoints[guard->current_waypoint];
                float dx = wp.x - guard->pos.x;
                float dy = wp.y - guard->pos.y;
                if (dx * dx + dy * dy < 36.0f) {
                    guard->current_waypoint = (guard->current_waypoint + 1) % guard->waypoint_count;
                } else {
                    guard_steer_towards(guard, map, wp, 1.0f, dt);
                }
            }
            break;

        case GUARD_SUSPICIOUS:
            guard_steer_towards(guard, map, guard->last_known_pos, 0.82f, dt);
            break;

        case GUARD_ALERT:
            guard_steer_towards(guard, map, guard->last_known_pos, 1.48f, dt);
            break;

        case GUARD_UNCONSCIOUS:
            break;
    }
}