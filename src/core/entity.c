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

void agent_init(Agent *agent, AgentRole role, Vec2 start_pos) {
    agent->role      = role;
    agent->pos       = start_pos;
    agent->radius    = 11.0f;
    agent->speed     = (role == ROLE_INFILTRATOR) ? 145.0f : 115.0f;
    agent->active    = true;
    agent->extracted = false;
}

void terminal_init(Terminal *term, Vec2 pos, float duration) {
    term->pos           = pos;
    term->radius        = 14.0f;
    term->hack_progress = 0.0f;
    term->hack_duration = (duration > 0.1f) ? duration : 2.5f;
    term->hacked        = false;
}

void guard_init(Guard *guard, Vec2 start_pos, const Vec2 *waypoints, int waypoint_count) {
    guard->pos              = start_pos;
    guard->facing_angle     = 0.0f;
    guard->radius           = 12.0f;
    guard->move_speed       = 85.0f;
    guard->vision_range     = 175.0f;
    guard->vision_fov       = (float)M_PI / 3.0f; /* 60 grados */
    guard->state            = GUARD_PATROL;
    guard->alert_meter      = 0.0f;
    guard->last_known_pos   = start_pos;
    guard->current_waypoint = 0;

    if (waypoint_count > MAX_PATROL_POINTS) waypoint_count = MAX_PATROL_POINTS;
    guard->waypoint_count = waypoint_count;
    for (int i = 0; i < waypoint_count; ++i) {
        guard->waypoints[i] = waypoints[i];
    }
}

void agent_update(Agent *agent, const TileMap *map, Vec2 move_dir, float dt) {
    if (!agent->active || agent->extracted) return;

    float len = sqrtf(move_dir.x * move_dir.x + move_dir.y * move_dir.y);
    if (len > 0.001f) {
        move_dir.x /= len;
        move_dir.y /= len;

        agent->pos.x += move_dir.x * agent->speed * dt;
        agent->pos.y += move_dir.y * agent->speed * dt;
        agent->pos = map_resolve_collision(map, agent->pos, agent->radius);
    }
}

bool guard_can_see_point(const Guard *guard, const TileMap *map, Vec2 target) {
    float dx = target.x - guard->pos.x;
    float dy = target.y - guard->pos.y;
    float dist_sq = dx * dx + dy * dy;

    if (dist_sq > guard->vision_range * guard->vision_range) return false;

    float dist = sqrtf(dist_sq);
    if (dist <= 0.001f) return true;

    float dir_x = dx / dist;
    float dir_y = dy / dist;
    float fwd_x = cosf(guard->facing_angle);
    float fwd_y = sinf(guard->facing_angle);

    float dot = dir_x * fwd_x + dir_y * fwd_y;
    float cos_half_fov = cosf(guard->vision_fov * 0.5f);
    if (dot < cos_half_fov) return false;

    return map_has_line_of_sight(map, guard->pos, target);
}

static void guard_steer_towards(Guard *guard, const TileMap *map, Vec2 target, float speed_mult, float dt) {
    float dx = target.x - guard->pos.x;
    float dy = target.y - guard->pos.y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist <= 1.0f) return;

    float target_angle = atan2f(dy, dx);
    guard->facing_angle = move_towards_angle(guard->facing_angle, target_angle, 4.5f * dt);

    float move_dist = guard->move_speed * speed_mult * dt;
    if (move_dist > dist) move_dist = dist;

    guard->pos.x += (dx / dist) * move_dist;
    guard->pos.y += (dy / dist) * move_dist;
    guard->pos = map_resolve_collision(map, guard->pos, guard->radius);
}

void guard_update(Guard *guard, const TileMap *map, const Agent *agents, int agent_count, float dt) {
    bool sees_any = false;
    Vec2 spotted_pos = guard->last_known_pos;

    for (int i = 0; i < agent_count; ++i) {
        if (!agents[i].active || agents[i].extracted) continue;
        if (guard_can_see_point(guard, map, agents[i].pos)) {
            sees_any = true;
            spotted_pos = agents[i].pos;
            break;
        }
    }

    if (sees_any) {
        guard->last_known_pos = spotted_pos;
        guard->alert_meter += 1.6f * dt;
        if (guard->alert_meter >= 1.0f) {
            guard->alert_meter = 1.0f;
            guard->state = GUARD_ALERT;
        } else if (guard->state == GUARD_PATROL) {
            guard->state = GUARD_SUSPICIOUS;
        }
    } else {
        guard->alert_meter -= 0.35f * dt;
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
            guard_steer_towards(guard, map, guard->last_known_pos, 0.75f, dt);
            break;

        case GUARD_ALERT:
            guard_steer_towards(guard, map, guard->last_known_pos, 1.45f, dt);
            break;
    }
}