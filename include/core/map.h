#ifndef CORE_MAP_H
#define CORE_MAP_H

#include "types.h"

typedef enum {
    TILE_FLOOR      = 0,
    TILE_WALL       = 1,
    TILE_DOOR_CLOSED = 2,
    TILE_DOOR_OPEN   = 3,
    TILE_EXTRACTION  = 4
} TileType;

typedef struct {
    int      width;
    int      height;
    TileType tiles[MAP_MAX_HEIGHT][MAP_MAX_WIDTH];
} TileMap;

/* Inicializa un mapa vacío rodeado de muros exteriores */
void map_init_default(TileMap *map, int width, int height);

/* Consultas de grilla y física */
bool map_in_bounds(const TileMap *map, int gx, int gy);
bool map_is_walkable(const TileMap *map, int gx, int gy);
bool map_blocks_sight(const TileMap *map, int gx, int gy);

/* Resuelve colisiones de un círculo (agente/guardia) contra celdas sólidas */
Vec2 map_resolve_collision(const TileMap *map, Vec2 pos, float radius);

/* Devuelve true si existe línea de visión despejada entre dos puntos en coordenadas de mundo */
bool map_has_line_of_sight(const TileMap *map, Vec2 origin, Vec2 target);

#endif /* CORE_MAP_H */