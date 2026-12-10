static void draw_map(const TileMap *map, uint32_t tick) {
    float pulse = 0.5f + 0.5f * sinf((float)tick * 0.08f);

    /* 1. Piso y sombras proyectadas por muros */
    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            int px = x * (int)TILE_SIZE;
            int py = y * (int)TILE_SIZE;
            int sz = (int)TILE_SIZE;
            TileType t = map->tiles[y][x];

            if (t == TILE_FLOOR || t == TILE_DOOR_OPEN || t == TILE_DOOR_CLOSED) {
                Color base = ((x + y) % 2 == 0) ? (Color){26, 30, 38, 255} : (Color){29, 34, 43, 255};
                DrawRectangle(px, py, sz, sz, base);
                DrawRectangleLines(px, py, sz, sz, (Color){35, 41, 51, 255});

                if (y > 0 && map->tiles[y - 1][x] == TILE_WALL) {
                    DrawRectangle(px, py, sz, 6, (Color){10, 12, 16, 130});
                }
                if (x > 0 && map->tiles[y][x - 1] == TILE_WALL) {
                    DrawRectangle(px, py, 5, sz, (Color){10, 12, 16, 100});
                }
            } else if (t == TILE_EXTRACTION) {
                unsigned char glow = (unsigned char)(140 + (int)(90.0f * pulse));
                DrawRectangle(px, py, sz, sz, (Color){20, 75, 48, 255});
                DrawRectangleLinesEx((Rectangle){(float)px + 2, (float)py + 2, (float)sz - 4, (float)sz - 4},
                                     2.0f, (Color){70, 235, 145, glow});
                DrawText("EXIT", px + 5, py + 11, 10, (Color){140, 255, 185, glow});
            }
        }
    }

    /* 2. Muros continuos con bisel y puertas orientadas según muros vecinos */
    for (int y = 0; y < map->height; ++y) {
        for (int x = 0; x < map->width; ++x) {
            int px = x * (int)TILE_SIZE;
            int py = y * (int)TILE_SIZE;
            int sz = (int)TILE_SIZE;
            TileType t = map->tiles[y][x];

            if (t == TILE_WALL) {
                bool wall_up    = (y > 0 && map->tiles[y - 1][x] == TILE_WALL);
                bool wall_down  = (y + 1 < map->height && map->tiles[y + 1][x] == TILE_WALL);
                bool wall_left  = (x > 0 && map->tiles[y][x - 1] == TILE_WALL);
                bool wall_right = (x + 1 < map->width && map->tiles[y][x + 1] == TILE_WALL);

                DrawRectangle(px, py, sz, sz, (Color){36, 43, 56, 255});
                if (!wall_up)    DrawRectangle(px, py, sz, 3, (Color){84, 98, 122, 255});
                if (!wall_down)  DrawRectangle(px, py + sz - 4, sz, 4, (Color){16, 20, 27, 255});
                if (!wall_left)  DrawRectangle(px, py, 2, sz, (Color){66, 78, 98, 255});
                if (!wall_right) DrawRectangle(px + sz - 2, py, 2, sz, (Color){20, 24, 32, 255});
            } else if (t == TILE_DOOR_CLOSED || t == TILE_DOOR_OPEN) {
                bool vertical = (y > 0 && map->tiles[y - 1][x] == TILE_WALL) ||
                                (y + 1 < map->height && map->tiles[y + 1][x] == TILE_WALL);
                bool closed = (t == TILE_DOOR_CLOSED);

                if (vertical) {
                    /* Marcos arriba y abajo */
                    DrawRectangle(px + 10, py, 12, 4, (Color){95, 105, 120, 255});
                    DrawRectangle(px + 10, py + sz - 4, 12, 4, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 12, py + 4, 8, sz - 8, (Color){205, 120, 42, 255});
                        DrawRectangleLines(px + 12, py + 4, 8, sz - 8, (Color){250, 180, 90, 255});
                        DrawCircle(px + sz / 2, py + sz / 2, 2.2f, (Color){255, 75, 75, 255});
                    } else {
                        /* Hoja abierta pivotada hacia un costado */
                        DrawRectangle(px + 12, py + 3, 14, 5, (Color){155, 95, 42, 210});
                        DrawCircle(px + 16, py + 5, 2.0f, (Color){80, 235, 135, 230});
                    }
                } else {
                    /* Marcos izquierda y derecha */
                    DrawRectangle(px, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    DrawRectangle(px + sz - 4, py + 10, 4, 12, (Color){95, 105, 120, 255});
                    if (closed) {
                        DrawRectangle(px + 4, py + 12, sz - 8, 8, (Color){205, 120, 42, 255});
                        DrawRectangleLines(px + 4, py + 12, sz - 8, 8, (Color){250, 180, 90, 255});
                        DrawCircle(px + sz / 2, py + sz / 2, 2.2f, (Color){255, 75, 75, 255});
                    } else {
                        DrawRectangle(px + 3, py + 12, 5, 14, (Color){155, 95, 42, 210});
                        DrawCircle(px + 5, py + 16, 2.0f, (Color){80, 235, 135, 230});
                    }
                }
            }
        }
    }
}