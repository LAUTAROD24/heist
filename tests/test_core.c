#include "core/entity.h"
#include "core/map.h"
#include "core/simulation.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static bool float_eq(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

static void test_map_collision_and_los(void) {
    TileMap map;
    map_init_default(&map, 10, 10);
    map.tiles[4][4] = TILE_WALL;

    assert(!map_is_walkable(&map, 4, 4));
    assert(map_blocks_sight(&map, 4, 4));

    Vec2 left_of_wall  = {3.5f * TILE_SIZE, 4.5f * TILE_SIZE};
    Vec2 right_of_wall = {5.5f * TILE_SIZE, 4.5f * TILE_SIZE};
    Vec2 clear_target  = {3.5f * TILE_SIZE, 2.5f * TILE_SIZE};

    assert(!map_has_line_of_sight(&map, left_of_wall, right_of_wall));
    assert(map_has_line_of_sight(&map, left_of_wall, clear_target));

    Vec2 penetrating_pos = {4.0f * TILE_SIZE - 4.0f, 4.5f * TILE_SIZE};
    Vec2 resolved = map_resolve_collision(&map, penetrating_pos, 10.0f);
    assert(resolved.x <= 4.0f * TILE_SIZE - 10.0f + 0.01f);

    Vec2 astar_start = {3.5f * TILE_SIZE, 2.5f * TILE_SIZE};
    Vec2 astar_goal  = {5.5f * TILE_SIZE, 5.5f * TILE_SIZE};
    Vec2 next_pt = map_find_next_step_astar(&map, astar_start, astar_goal, false);
    assert(fabsf(next_pt.x - astar_start.x) > 0.1f || fabsf(next_pt.y - astar_start.y) > 0.1f);

    printf("[PASS] test_map_collision_and_los\n");
}

static void test_guard_vision_and_alert_fsm(void) {
    TileMap map;
    map_init_default(&map, 15, 15);

    Guard guard;
    guard_init(&guard, (Vec2){3.0f * TILE_SIZE, 5.0f * TILE_SIZE}, NULL, 0);
    guard.facing_angle = 0.0f;

    Agent agent;
    agent_init(&agent, ROLE_INFILTRATOR, 0, (Vec2){6.0f * TILE_SIZE, 5.0f * TILE_SIZE});

    assert(guard_can_see_point(&guard, &map, agent.pos));

    for (int i = 0; i < 60; ++i) {
        guard_update(&guard, &map, &guard, 1, &agent, 1, false, FIXED_DT);
    }
    assert(guard.state == GUARD_ALERT);

    guard.pos = (Vec2){3.0f * TILE_SIZE, 5.0f * TILE_SIZE};
    map.tiles[5][4] = TILE_DOOR_CLOSED;
    assert(!guard_can_see_point(&guard, &map, agent.pos));

    printf("[PASS] test_guard_vision_and_alert_fsm\n");
}

static void test_deterministic_replay(void) {
    WorldState world;
    sim_init_level_one(&world, 42);
    sim_set_plan(&world, APPROACH_LOUD, ENTRY_SOUTH_DUCT);
    sim_begin_heist(&world);

    InputCommand cmd = {0};
    cmd.active_agent = 0;
    cmd.move_dir = (Vec2){1.0f, 0.0f};

    for (int t = 0; t < 90; ++t) {
        sim_step(&world, &cmd, FIXED_DT);
    }

    Vec2 recorded_agent_pos = world.agents[0].pos;
    Vec2 recorded_guard_pos = world.guards[0].pos;
    uint32_t recorded_ticks = world.tick;

    sim_enter_replay(&world);
    InputCommand empty_cmd = {0};

    for (uint32_t t = 0; t < recorded_ticks; ++t) {
        sim_step(&world, &empty_cmd, FIXED_DT);
    }

    assert(world.approach == APPROACH_LOUD);
    assert(world.entry == ENTRY_SOUTH_DUCT);
    assert(float_eq(world.agents[0].pos.x, recorded_agent_pos.x, 0.0001f));
    assert(float_eq(world.agents[0].pos.y, recorded_agent_pos.y, 0.0001f));
    assert(float_eq(world.guards[0].pos.x, recorded_guard_pos.x, 0.0001f));
    assert(float_eq(world.guards[0].pos.y, recorded_guard_pos.y, 0.0001f));

    printf("[PASS] test_deterministic_replay\n");
}

static void test_level_two_lasers_and_armored_guards(void) {
    WorldState world;
    sim_init_level(&world, 2, 99);
    assert(world.terminal_count == 2);
    assert(world.laser_count == 2);
    assert(world.guards[2].armored);

    SecurityLaser laser;
    laser_init(&laser, (Vec2){100.0f, 100.0f}, (Vec2){200.0f, 100.0f}, 4.0f, 0.0f);
    Agent a;
    agent_init(&a, ROLE_HACKER, 0, (Vec2){150.0f, 100.0f});
    assert(laser_update(&laser, &a, 1, 0.1f));

    printf("[PASS] test_level_two_lasers_and_armored_guards\n");
}

static void test_imperial_diamond_upgrades_and_squad_follow(void) {
    WorldState world = {0};
    sim_init_level(&world, 3, 123);
    assert(world.level_id == 3);
    assert(world.terminal_count == 3);
    assert(world.laser_count == 3);
    assert(world.loot[0].type == LOOT_IMPERIAL_DIAMOND);
    assert(world.loot[0].glass_cased);

    world.career_cash = 3000000;
    assert(sim_buy_upgrade(&world, UPGRADE_PLASMA_DRILL));
    assert(world.upgrades[UPGRADE_PLASMA_DRILL]);
    assert(world.career_cash == 1500000);

    sim_begin_heist(&world);
    InputCommand cmd = {0};
    cmd.toggle_follow = true;
    sim_step(&world, &cmd, FIXED_DT);
    assert(world.squad_follow);

    printf("[PASS] test_imperial_diamond_upgrades_and_squad_follow\n");
}

int main(void) {
    printf("=== Ejecutando Suite de Pruebas del Core ===\n");
    test_map_collision_and_los();
    test_guard_vision_and_alert_fsm();
    test_deterministic_replay();
    test_level_two_lasers_and_armored_guards();
    test_imperial_diamond_upgrades_and_squad_follow();
    printf("=== Todas las pruebas pasaron exitosamente ===\n");
    return 0;
}