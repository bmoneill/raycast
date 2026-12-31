#include "unity.h"

#include "raycast/raycast.h"

#include <math.h>

#define EPSILON       0.001f
#define WALL_RADIUS   RAYCAST_WALL_COLLISION_RADIUS
#define SPRITE_RADIUS RAYCAST_SPRITE_COLLISION_RADIUS

Raycaster*    raycaster = NULL;
RaycastCamera camera;

static void   init_map(int w, int h) {
    raycast_destroy(raycaster);
    raycaster = raycast_init(w, h);
    TEST_ASSERT_NOT_NULL(raycaster);
    RaycastRect all = { 0, 0, w, h };
    raycast_erase(raycaster, &all);
}

static void add_wall(int x, int y, int w, int h) {
    RaycastRect rect  = { x, y, w, h };
    int         color = 0xFF00FF00;
    raycast_draw(raycaster, &rect, &color);
}

static RaycastSprite* add_sprite(float x, float y, int collides) {
    RaycastSprite* sprite = raycast_sprite_create(x, y, NULL, collides);
    TEST_ASSERT_NOT_NULL(sprite);
    raycast_add_sprite(raycaster, sprite);
    return sprite;
}

static void set_camera(float x, float y, float dirX, float dirY) {
    camera = (RaycastCamera){ x, y, dirX, dirY, -dirY, dirX, 90 };
}

static void move(RaycastDirection direction, float speed) {
    raycast_move_camera_with_collision(raycaster, &camera, direction, speed);
}

static void assert_position(float x, float y) {
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, x, camera.posX);
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, y, camera.posY);
}

void setUp(void) {
    init_map(20, 20);
    set_camera(10.5f, 10.5f, 1.0f, 0.0f);
}

void tearDown(void) {
    raycast_destroy(raycaster);
    raycaster = NULL;
}

void test_rotate_camera_rotates_direction_and_plane(void) {
    camera = (RaycastCamera){ 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.66f, 90 };
    raycast_rotate_camera(&camera, acosf(0.0f));
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, 0.0f, camera.dirX);
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, 1.0f, camera.dirY);
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, -0.66f, camera.planeX);
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, 0.0f, camera.planeY);
}

void test_rotate_camera_keeps_plane_perpendicular(void) {
    camera = (RaycastCamera){ 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.66f, 90 };
    for (int i = 0; i < 100; i++) {
        raycast_rotate_camera(&camera, (i % 3 == 0) ? -0.4f : 0.1f);
        float dot = camera.dirX * camera.planeX + camera.dirY * camera.planeY;
        float det = camera.dirX * camera.planeY - camera.dirY * camera.planeX;
        TEST_ASSERT_FLOAT_WITHIN(EPSILON, 0.0f, dot);
        TEST_ASSERT_FLOAT_WITHIN(EPSILON, 0.66f, det);
    }
}

void test_move_camera_ignores_walls(void) {
    add_wall(11, 0, 1, 20);
    raycast_move_camera(&camera, RAYCAST_FORWARD, 1.0f);
    assert_position(11.5f, 10.5f);
}

void test_move_directions(void) {
    move(RAYCAST_FORWARD, 0.5f);
    assert_position(11.0f, 10.5f);
    move(RAYCAST_BACKWARD, 1.0f);
    assert_position(10.0f, 10.5f);
    move(RAYCAST_LEFT, 0.5f);
    assert_position(10.0f, 10.0f);
    move(RAYCAST_RIGHT, 1.0f);
    assert_position(10.0f, 11.0f);
    move(RAYCAST_FORWARD, -1.0f);
    assert_position(9.0f, 11.0f);
}

void test_collides(void) {
    add_wall(5, 6, 1, 1);
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 5.0f, 6.0f));
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 5.9f, 6.9f));
    TEST_ASSERT_FALSE(raycast_collides(raycaster, 6.0f, 6.0f));
    TEST_ASSERT_FALSE(raycast_collides(raycaster, 4.9f, 6.0f));
}

void test_collides_outside_map(void) {
    TEST_ASSERT_TRUE(raycast_collides(raycaster, -0.1f, 5.0f));
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 5.0f, -0.1f));
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 20.0f, 5.0f));
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 5.0f, 20.0f));
    TEST_ASSERT_TRUE(raycast_collides(raycaster, NAN, 5.0f));
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 5.0f, INFINITY));
}

void test_collides_sprites(void) {
    add_sprite(5.5f, 5.5f, 1);
    add_sprite(8.5f, 8.5f, 0);
    TEST_ASSERT_TRUE(raycast_collides_sprites(raycaster, 5.5f, 5.5f));
    TEST_ASSERT_TRUE(raycast_collides_sprites(raycaster, 5.75f, 5.5f));
    TEST_ASSERT_FALSE(raycast_collides_sprites(raycaster, 5.85f, 5.5f));
    TEST_ASSERT_FALSE(raycast_collides_sprites(raycaster, 8.5f, 8.5f));
}

void test_null_arguments(void) {
    TEST_ASSERT_FALSE(raycast_collides(NULL, 1.0f, 1.0f));
    TEST_ASSERT_FALSE(raycast_collides_sprites(NULL, 1.0f, 1.0f));
    raycast_move_camera(NULL, RAYCAST_FORWARD, 1.0f);
    raycast_rotate_camera(NULL, 1.0f);
    raycast_move_camera_with_collision(raycaster, NULL, RAYCAST_FORWARD, 1.0f);
    raycast_move_camera_with_collision(NULL, &camera, RAYCAST_FORWARD, 1.0f);
    assert_position(10.5f, 10.5f);
}

void test_wall_is_not_skipped(void) {
    float speeds[] = { 0.05f, 0.5f, 2.0f, 5.0f, 45.0f };
    add_wall(12, 0, 1, 20);
    for (int i = 0; i < 5; i++) {
        set_camera(10.5f, 10.5f, 1.0f, 0.0f);
        for (int j = 0; j < 100; j++) {
            move(RAYCAST_FORWARD, speeds[i]);
        }
        TEST_ASSERT_FLOAT_WITHIN(0.1f + EPSILON, 12.0f - WALL_RADIUS, camera.posX);
        TEST_ASSERT_TRUE(camera.posX <= 12.0f - WALL_RADIUS + EPSILON);
        TEST_ASSERT_EQUAL_FLOAT(10.5f, camera.posY);
    }
}

void test_negative_speed_stops_at_wall(void) {
    add_wall(8, 0, 1, 20);
    move(RAYCAST_FORWARD, -5.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.1f + EPSILON, 9.0f + WALL_RADIUS, camera.posX);
    TEST_ASSERT_TRUE(camera.posX >= 9.0f + WALL_RADIUS - EPSILON);
}

void test_sprite_is_not_skipped(void) {
    float speeds[] = { 0.05f, 0.5f, 2.0f, 45.0f };
    add_sprite(12.5f, 10.5f, 1);
    for (int i = 0; i < 4; i++) {
        set_camera(10.5f, 10.5f, 1.0f, 0.0f);
        for (int j = 0; j < 50; j++) {
            move(RAYCAST_FORWARD, speeds[i]);
        }
        TEST_ASSERT_FLOAT_WITHIN(0.1f + EPSILON, 12.5f - SPRITE_RADIUS, camera.posX);
        TEST_ASSERT_FALSE(raycast_collides_sprites(raycaster, camera.posX, camera.posY));
    }
}

void test_sprite_without_collision_is_ignored(void) {
    add_sprite(12.5f, 10.5f, 0);
    move(RAYCAST_FORWARD, 4.0f);
    assert_position(14.5f, 10.5f);
}

void test_slides_along_walls(void) {
    float dir = sqrtf(0.5f);
    add_wall(12, 0, 1, 20);
    set_camera(11.0f, 5.5f, dir, dir);
    move(RAYCAST_FORWARD, 5.0f);
    TEST_ASSERT_TRUE(camera.posX <= 12.0f - WALL_RADIUS + EPSILON);
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, 5.5f + 5.0f * dir, camera.posY);

    init_map(20, 20);
    add_wall(0, 12, 20, 1);
    set_camera(5.5f, 11.0f, dir, dir);
    move(RAYCAST_FORWARD, 5.0f);
    TEST_ASSERT_FLOAT_WITHIN(EPSILON, 5.5f + 5.0f * dir, camera.posX);
    TEST_ASSERT_TRUE(camera.posY <= 12.0f - WALL_RADIUS + EPSILON);
}

void test_stops_in_corner(void) {
    set_camera(18.5f, 18.5f, 1.0f, 0.7f);
    for (int i = 0; i < 50; i++) {
        move(RAYCAST_FORWARD, 0.5f);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.1f + EPSILON, 20.0f - WALL_RADIUS, camera.posX);
    TEST_ASSERT_FLOAT_WITHIN(0.1f + EPSILON, 20.0f - WALL_RADIUS, camera.posY);
    move(RAYCAST_BACKWARD, 1.0f);
    TEST_ASSERT_TRUE(camera.posX < 19.0f);
}

void test_does_not_pass_between_diagonal_walls(void) {
    add_wall(11, 10, 1, 1);
    add_wall(10, 11, 1, 1);
    set_camera(10.5f, 10.5f, 1.0f, 1.0f);
    move(RAYCAST_FORWARD, 3.0f);
    TEST_ASSERT_TRUE(camera.posX < 11.0f);
    TEST_ASSERT_TRUE(camera.posY < 11.0f);
}

void test_passes_one_cell_corridor(void) {
    add_wall(0, 9, 20, 1);
    add_wall(0, 11, 20, 1);
    set_camera(1.5f, 10.5f, 1.0f, 0.1f);
    for (int i = 0; i < 40; i++) {
        move(RAYCAST_FORWARD, 0.5f);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.1f + EPSILON, 20.0f - WALL_RADIUS, camera.posX);
    TEST_ASSERT_TRUE(camera.posY <= 11.0f - WALL_RADIUS + EPSILON);
}

void test_moves_away_from_wall_inside_radius(void) {
    add_wall(12, 0, 1, 20);
    set_camera(11.95f, 10.5f, 1.0f, 0.0f);
    move(RAYCAST_FORWARD, 0.5f);
    assert_position(11.95f, 10.5f);
    move(RAYCAST_RIGHT, 2.0f);
    assert_position(11.95f, 12.5f);
    move(RAYCAST_BACKWARD, 0.05f);
    assert_position(11.9f, 12.5f);
    move(RAYCAST_BACKWARD, 1.0f);
    assert_position(10.9f, 12.5f);
}

void test_moves_out_of_wall(void) {
    add_wall(12, 10, 1, 1);
    set_camera(12.5f, 10.5f, 1.0f, 0.0f);
    move(RAYCAST_BACKWARD, 1.0f);
    assert_position(11.5f, 10.5f);
    move(RAYCAST_FORWARD, 1.0f);
    TEST_ASSERT_TRUE(camera.posX <= 12.0f - WALL_RADIUS + EPSILON);
}

void test_moves_away_from_sprite_inside_radius(void) {
    add_sprite(10.6f, 10.5f, 1);
    move(RAYCAST_FORWARD, 0.05f);
    assert_position(10.5f, 10.5f);
    move(RAYCAST_BACKWARD, 1.0f);
    assert_position(9.5f, 10.5f);
}

void test_moves_out_between_sprites(void) {
    float dir = sqrtf(0.5f);
    add_sprite(10.6f, 10.6f, 1);
    add_sprite(10.4f, 10.4f, 1);
    set_camera(10.5f, 10.5f, dir, -dir);
    move(RAYCAST_FORWARD, 1.0f);
    assert_position(10.5f + dir, 10.5f - dir);
}

void test_long_moves_stay_inside_map(void) {
    float speeds[] = { 45.0f, 1e6f, 1e30f, -1e30f };
    for (int i = 0; i < 4; i++) {
        set_camera(10.5f, 10.5f, 0.0f, 90.0f);
        move(RAYCAST_FORWARD, speeds[i]);
        TEST_ASSERT_FLOAT_WITHIN(EPSILON, 10.5f, camera.posX);
        TEST_ASSERT_TRUE(camera.posY >= WALL_RADIUS - EPSILON);
        TEST_ASSERT_TRUE(camera.posY <= 20.0f - WALL_RADIUS + EPSILON);
    }
}

void test_non_finite_moves_are_ignored(void) {
    move(RAYCAST_FORWARD, NAN);
    assert_position(10.5f, 10.5f);
    move(RAYCAST_FORWARD, INFINITY);
    assert_position(10.5f, 10.5f);
    camera.dirX = NAN;
    move(RAYCAST_FORWARD, 1.0f);
    assert_position(10.5f, 10.5f);
}

void test_large_map(void) {
    init_map(800, 600);
    add_wall(700, 0, 1, 600);
    set_camera(90.0f, 110.0f, 1.0f, 0.0f);
    move(RAYCAST_FORWARD, 45.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 135.0f, camera.posX);
    move(RAYCAST_FORWARD, 1e9f);
    TEST_ASSERT_FLOAT_WITHIN(0.1f + 0.05f, 700.0f - WALL_RADIUS, camera.posX);
}

void test_does_not_enter_wall_from_edge(void) {
    /* Room with walls around it: (1, 1) is on the corner of the walls. */
    init_map(10, 10);
    add_wall(0, 0, 10, 1);
    add_wall(0, 9, 10, 1);
    add_wall(0, 0, 1, 10);
    add_wall(9, 0, 1, 10);
    float starts[][2] = { { 1, 1 }, { 9, 9 }, { 9, 5 }, { 5, 9 }, { 1, 5 } };
    for (int i = 0; i < 5; i++) {
        for (int dirX = -1; dirX <= 1; dirX++) {
            for (int dirY = -1; dirY <= 1; dirY++) {
                set_camera(starts[i][0], starts[i][1], dirX, dirY);
                move(RAYCAST_FORWARD, 30.0f);
                TEST_ASSERT_TRUE(camera.posX >= 1.0f && camera.posX <= 9.0f);
                TEST_ASSERT_TRUE(camera.posY >= 1.0f && camera.posY <= 9.0f);
            }
        }
    }

    /* The camera can still move away from the edge. */
    set_camera(1.0f, 1.0f, 1.0f, 1.0f);
    move(RAYCAST_FORWARD, 2.0f);
    assert_position(3.0f, 3.0f);
}
