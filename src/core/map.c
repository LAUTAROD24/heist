#include "core/map.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void map_init_default(TileMap *map, int width, int height) {
    if (width > MAP_MAX_WIDTH) width = MAP_MAX_WIDTH;
    if (height > MAP_MAX_HEIGHT) height = MAP_MAX_HEIGHT;
    map->width = width;
    map->height = height;

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            bool is_border = (x == 0 || y == 0 || x == width - 1 || y == height - 1);
            map->tiles[y][x] = is_border ? TILE_WALL : TILE_FLOOR;
        }
    }
    map_snapshot_initial(map);
}

void map_snapshot_initial(TileMap *map) {
    memcpy(map->initial_tiles, map->tiles, sizeof(map->tiles));
}

bool map_in_bounds(const TileMap *map, int gx, int gy) {
    return gx >= 0 && gx < map->width && gy >= 0 && gy < map->height;
}

bool map_is_walkable(const TileMap *map, int gx, int gy) {
    if (!map_in_bounds(map, gx, gy)) return false;
    TileType t = map->tiles[gy][gx];
    return (t == TILE_FLOOR || t == TILE_DOOR_OPEN || t == TILE_EXTRACTION);
}

bool map_blocks_sight(const TileMap *map, int gx, int gy) {
    if (!map_in_bounds(map, gx, gy)) return true;
    TileType t = map->tiles[gy][gx];
    return (t == TILE_WALL || t == TILE_DOOR_CLOSED || t == TILE_VAULT_DOOR);
}

Vec2 map_resolve_collision(const TileMap *map, Vec2 pos, float radius) {
    int min_gx = (int)floorf((pos.x - radius) / TILE_SIZE);
    int max_gx = (int)floorf((pos.x + radius) / TILE_SIZE);
    int min_gy = (int)floorf((pos.y - radius) / TILE_SIZE);
    int max_gy = (int)floorf((pos.y + radius) / TILE_SIZE);

    for (int gy = min_gy; gy <= max_gy; ++gy) {
        for (int gx = min_gx; gx <= max_gx; ++gx) {
            if (map_is_walkable(map, gx, gy)) continue;

            float tile_min_x = (float)gx * TILE_SIZE;
            float tile_max_x = tile_min_x + TILE_SIZE;
            float tile_min_y = (float)gy * TILE_SIZE;
            float tile_max_y = tile_min_y + TILE_SIZE;

            float closest_x = fmaxf(tile_min_x, fminf(pos.x, tile_max_x));
            float closest_y = fmaxf(tile_min_y, fminf(pos.y, tile_max_y));

            float dx = pos.x - closest_x;
            float dy = pos.y - closest_y;
            float dist_sq = dx * dx + dy * dy;

            if (dist_sq < radius * radius) {
                float dist = sqrtf(dist_sq);
                if (dist > 0.0001f) {
                    float overlap = radius - dist;
                    pos.x += (dx / dist) * overlap;
                    pos.y += (dy / dist) * overlap;
                } else {
                    pos.x += radius;
                }
            }
        }
    }
    return pos;
}

bool map_has_line_of_sight(const TileMap *map, Vec2 origin, Vec2 target) {
    float dx = target.x - origin.x;
    float dy = target.y - origin.y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist <= 0.001f) return true;

    const float step_size = TILE_SIZE * 0.25f;
    int steps = (int)(dist / step_size);
    if (steps < 1) steps = 1;
    float step_x = dx / (float)steps;
    float step_y = dy / (float)steps;

    float cur_x = origin.x;
    float cur_y = origin.y;

    for (int i = 0; i < steps; ++i) {
        int gx = (int)floorf(cur_x / TILE_SIZE);
        int gy = (int)floorf(cur_y / TILE_SIZE);
        if (map_blocks_sight(map, gx, gy)) {
            return false;
        }
        cur_x += step_x;
        cur_y += step_y;
    }
    return true;
}

static bool astar_passable(const TileMap *map, int gx, int gy, bool can_open_doors) {
    if (!map_in_bounds(map, gx, gy)) return false;
    TileType t = map->tiles[gy][gx];
    if (t == TILE_FLOOR || t == TILE_DOOR_OPEN || t == TILE_EXTRACTION) return true;
    if (can_open_doors && t == TILE_DOOR_CLOSED) return true;
    return false;
}

Vec2 map_find_next_step_astar(const TileMap *map, Vec2 start, Vec2 goal, bool can_open_doors) {
    if (map_has_line_of_sight(map, start, goal)) return goal;

    int sx = (int)floorf(start.x / TILE_SIZE);
    int sy = (int)floorf(start.y / TILE_SIZE);
    int gx = (int)floorf(goal.x / TILE_SIZE);
    int gy = (int)floorf(goal.y / TILE_SIZE);

    if (!map_in_bounds(map, sx, sy) || !map_in_bounds(map, gx, gy)) return goal;
    if (sx == gx && sy == gy) return goal;

    int g_score[MAP_MAX_HEIGHT][MAP_MAX_WIDTH];
    int f_score[MAP_MAX_HEIGHT][MAP_MAX_WIDTH];
    int parent_x[MAP_MAX_HEIGHT][MAP_MAX_WIDTH];
    int parent_y[MAP_MAX_HEIGHT][MAP_MAX_WIDTH];
    uint8_t state[MAP_MAX_HEIGHT][MAP_MAX_WIDTH]; /* 0: unvisited, 1: open, 2: closed */

    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            g_score[y][x]  = 1000000;
            f_score[y][x]  = 1000000;
            parent_x[y][x] = -1;
            parent_y[y][x] = -1;
            state[y][x]    = 0;
        }
    }

    g_score[sy][sx] = 0;
    f_score[sy][sx] = (abs(gx - sx) + abs(gy - sy)) * 10;
    state[sy][sx]   = 1;

    const int dx4[4] = {1, -1, 0, 0};
    const int dy4[4] = {0, 0, 1, -1};

    bool found = false;
    while (true) {
        int best_x = -1, best_y = -1, best_f = 1000000;
        for (int y = 0; y < map->height; ++y) {
            for (int x = 0; x < map->width; ++x) {
                if (state[y][x] == 1 && f_score[y][x] < best_f) {
                    best_f = f_score[y][x];
                    best_x = x;
                    best_y = y;
                }
            }
        }
        if (best_x == -1) break;
        if (best_x == gx && best_y == gy) {
            found = true;
            break;
        }

        state[best_y][best_x] = 2;

        for (int d = 0; d < 4; ++d) {
            int nx = best_x + dx4[d];
            int ny = best_y + dy4[d];
            if (!astar_passable(map, nx, ny, can_open_doors) && !(nx == gx && ny == gy)) continue;
            if (state[ny][nx] == 2) continue;

            int step_cost = (map->tiles[ny][nx] == TILE_DOOR_CLOSED) ? 25 : 10;
            int tentative_g = g_score[best_y][best_x] + step_cost;
            if (tentative_g < g_score[ny][nx]) {
                parent_x[ny][nx] = best_x;
                parent_y[ny][nx] = best_y;
                g_score[ny][nx]  = tentative_g;
                f_score[ny][nx]  = tentative_g + (abs(gx - nx) + abs(gy - ny)) * 10;
                state[ny][nx]    = 1;
            }
        }
    }

    if (!found) return goal;

    int cx = gx, cy = gy;
    while (parent_x[cy][cx] != -1) {
        int px = parent_x[cy][cx];
        int py = parent_y[cy][cx];
        if (px == sx && py == sy) {
            return (Vec2){((float)cx + 0.5f) * TILE_SIZE, ((float)cy + 0.5f) * TILE_SIZE};
        }
        cx = px;
        cy = py;
    }
    return goal;
}