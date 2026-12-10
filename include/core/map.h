#ifndef CORE_MAP_H
#define CORE_MAP_H

#include "types.h"

typedef enum {
    TILE_FLOOR       = 0,
    TILE_WALL        = 1,
    TILE_DOOR_CLOSED = 2,
    TILE_DOOR_OPEN   = 3,
    TILE_EXTRACTION  = 4,
    TILE_VAULT_DOOR  = 5
} TileType;

typedef struct {
    int      width;
    int      height;
    TileType tiles[MAP_MAX_HEIGHT][MAP_MAX_WIDTH];
    TileType initial_tiles[MAP_MAX_HEIGHT][MAP_MAX_WIDTH]; /* Para detectar puertas dejadas abiertas */
} TileMap;

void map_init_default(TileMap *map, int width, int height);
void map_snapshot_initial(TileMap *map);
bool map_in_bounds(const TileMap *map, int gx, int gy);
bool map_is_walkable(const TileMap *map, int gx, int gy);
bool map_blocks_sight(const TileMap *map, int gx, int gy);
Vec2 map_resolve_collision(const TileMap *map, Vec2 pos, float radius);
bool map_has_line_of_sight(const TileMap *map, Vec2 origin, Vec2 target);

#endif /* CORE_MAP_H */