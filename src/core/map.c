#include "core/map.h"
#include <math.h>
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