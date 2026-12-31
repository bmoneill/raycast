#include "unity.h"

#include "raycast/raycast.h"

#include <math.h>
#include <stdlib.h>

#define MAP_SIZE 20
#define W        160
#define H        120

#define BLACK  ((int) 0xFF000000)
#define WHITE  ((int) 0xFFFFFFFF)
#define RED    ((int) 0xFFFF0000)
#define GREEN  ((int) 0xFF00FF00)
#define BLUE   ((int) 0xFF0000FF)
#define YELLOW ((int) 0xFFFFFF00)

Raycaster*    raycaster = NULL;
SDL_Surface*  surface   = NULL;
SDL_Renderer* renderer  = NULL;

void          setUp(void) {
    raycaster = raycast_init(MAP_SIZE, MAP_SIZE);
    TEST_ASSERT_NOT_NULL(raycaster);
    for (int i = 0; i < MAP_SIZE * MAP_SIZE; i++) {
        raycaster->map[i] = RAYCAST_EMPTY;
    }

    surface = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_ARGB8888);
    TEST_ASSERT_NOT_NULL(surface);
    renderer = SDL_CreateSoftwareRenderer(surface);
    TEST_ASSERT_NOT_NULL(renderer);
}

void tearDown(void) {
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    raycast_destroy(raycaster);
    renderer  = NULL;
    surface   = NULL;
    raycaster = NULL;
}

static int pixel(int x, int y) {
    SDL_FlushRenderer(renderer);
    return ((int*) ((char*) surface->pixels + y * surface->pitch))[x];
}

static void clear(int color) {
    raycast_set_draw_color(renderer, &color);
    SDL_RenderClear(renderer);
}

static void set_cells(int x, int y, int w, int h, int value) {
    RaycastRect rect = { (float) x, (float) y, (float) w, (float) h };
    raycast_draw(raycaster, &rect, &value);
}

static RaycastTexture* create_texture(int color) {
    RaycastTexture* texture = raycast_texture_create(4, 4);
    TEST_ASSERT_NOT_NULL(texture);
    for (int i = 0; i < 4 * 4; i++) {
        texture->pixels[i] = color;
    }
    return texture;
}

/* Add a texture with a single color. IDs are assigned in order, starting at 0. */
static RaycastTexture* add_texture(int color) {
    RaycastTexture* texture = create_texture(color);
    raycast_add_texture(raycaster, texture);
    raycaster->textured = 1;
    return texture;
}

/* Count the pixels of a color in a column and store the first row that has it. */
static int count_column(int x, int color, int* first) {
    int count = 0;
    *first    = -1;
    for (int y = 0; y < H; y++) {
        if (pixel(x, y) == color) {
            *first = (count == 0) ? y : *first;
            count++;
        }
    }
    return count;
}

static int count_pixels(int color) {
    int count = 0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            count += (pixel(x, y) == color);
        }
    }
    return count;
}

void test_cast_returns_exact_distance(void) {
    int color = 0;
    set_cells(10, 0, 1, MAP_SIZE, RED);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 7.5f, raycast_cast(raycaster, 2.5f, 2.5f, 0.0f, &color));
    TEST_ASSERT_EQUAL_HEX32(RED, color);
    TEST_ASSERT_FLOAT_WITHIN(0.001f,
                             7.5f * sqrtf(2.0f),
                             raycast_cast(raycaster, 2.5f, 2.5f, 45.0f, &color));

    RaycastHit hit;
    raycast_cast_textured(raycaster, 2.5f, 2.5f, 45.0f, &hit);
    TEST_ASSERT_TRUE(hit.hit);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 7.5f * sqrtf(2.0f), hit.distance);
    TEST_ASSERT_EQUAL_INT(0, hit.side);
    TEST_ASSERT_EQUAL_HEX32(RED, hit.textureId);
}

void test_cast_does_not_skip_corners(void) {
    int color = 0;
    set_cells(5, 5, 1, 1, RED);
    /* Crosses 0.1 units of the cell next to its corner at (5, 6). */
    TEST_ASSERT_FLOAT_WITHIN(0.001f,
                             3.6f * sqrtf(2.0f),
                             raycast_cast(raycaster, 1.4f, 2.3f, 45.0f, &color));
    TEST_ASSERT_EQUAL_HEX32(RED, color);
}

void test_cast_miss(void) {
    int        color = BLUE;
    RaycastHit hit;
    TEST_ASSERT_EQUAL_FLOAT(0.0f, raycast_cast(raycaster, 5.5f, 5.5f, 30.0f, &color));
    TEST_ASSERT_EQUAL_HEX32(BLUE, color);
    raycast_cast_textured(raycaster, 5.5f, 5.5f, 30.0f, &hit);
    TEST_ASSERT_FALSE(hit.hit);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, hit.distance);

    /* Outside the map */
    set_cells(0, 0, MAP_SIZE, MAP_SIZE, RED);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, raycast_cast(raycaster, -0.5f, 5.5f, 0.0f, &color));
    raycast_cast_textured(raycaster, 1e20f, 5.5f, 180.0f, &hit);
    TEST_ASSERT_FALSE(hit.hit);
}

void test_cast_from_cell_boundary(void) {
    int        color = 0;
    RaycastHit hit;
    set_cells(4, 0, 1, MAP_SIZE, RED);

    raycast_cast_textured(raycaster, 5.0f, 5.5f, 180.0f, &hit);
    TEST_ASSERT_TRUE(hit.hit);
    TEST_ASSERT_TRUE(hit.distance > 0.0f && hit.distance < 0.001f);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, hit.wallX);
    TEST_ASSERT_TRUE(raycast_cast(raycaster, 5.0f, 5.5f, 180.0f, &color) > 0.0f);
    TEST_ASSERT_EQUAL_HEX32(RED, color);

    raycast_cast_textured(raycaster, 4.0f, 5.5f, 0.0f, &hit);
    TEST_ASSERT_TRUE(hit.hit);
    TEST_ASSERT_TRUE(hit.distance > 0.0f && hit.distance < 0.001f);

    raycast_cast_textured(raycaster, 5.0f, 5.5f, 0.0f, &hit);
    TEST_ASSERT_FALSE(hit.hit);
}

void test_cast_from_cell_corner(void) {
    RaycastHit hit;
    /* These cells touch the starting point, but the ray enters cell (4, 4). */
    set_cells(5, 4, 1, 1, RED);
    set_cells(4, 5, 1, 1, RED);
    raycast_cast_textured(raycaster, 5.0f, 5.0f, 200.0f, &hit);
    TEST_ASSERT_FALSE(hit.hit);

    set_cells(4, 4, 1, 1, BLUE);
    raycast_cast_textured(raycaster, 5.0f, 5.0f, 200.0f, &hit);
    TEST_ASSERT_TRUE(hit.hit);
    TEST_ASSERT_EQUAL_HEX32(BLUE, hit.textureId);
}

void test_cast_from_inside_wall(void) {
    int        color = 0;
    RaycastHit hit;
    set_cells(5, 5, 1, 1, RED);
    set_cells(8, 5, 1, 1, BLUE);
    float distance = raycast_cast(raycaster, 5.5f, 5.5f, 0.0f, &color);
    TEST_ASSERT_TRUE(distance > 0.0f && distance < 0.001f);
    TEST_ASSERT_EQUAL_HEX32(RED, color);

    raycast_cast_textured(raycaster, 5.5f, 5.5f, 0.0f, &hit);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.5f, hit.distance);
    TEST_ASSERT_EQUAL_HEX32(BLUE, hit.textureId);
}

void test_white_is_a_wall(void) {
    RaycastCamera camera = { 5.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int           color  = 0;
    set_cells(10, 0, 1, MAP_SIZE, WHITE);
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 10.5f, 10.5f));
    TEST_ASSERT_EQUAL_FLOAT(5.0f, raycast_cast(raycaster, 5.0f, 10.5f, 0.0f, &color));
    TEST_ASSERT_EQUAL_HEX32(WHITE, color);

    int background = BLACK;
    raycast_render(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_EQUAL_HEX32(WHITE, pixel(W / 2, H / 2));

    RaycastRect rect = { 0, 0, MAP_SIZE, MAP_SIZE };
    raycast_erase(raycaster, &rect);
    TEST_ASSERT_FALSE(raycast_collides(raycaster, 10.5f, 10.5f));
}

void test_negative_one_is_empty_in_textured_map(void) {
    RaycastCamera camera     = { 5.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int           background = BLACK;
    add_texture(RED);
    set_cells(0, 0, MAP_SIZE, MAP_SIZE, -1);
    TEST_ASSERT_FALSE(raycast_collides(raycaster, 10.5f, 10.5f));
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_EQUAL_INT(W * H, count_pixels(BLACK));

    set_cells(10, 0, 1, MAP_SIZE, 0);
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 10.5f, 10.5f));
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_EQUAL_HEX32(RED, pixel(W / 2, H / 2));
}

void test_flat_wall_has_constant_height(void) {
    RaycastCamera camera     = { 5.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int           background = BLACK;
    int           first;
    set_cells(10, 0, 1, MAP_SIZE, RED);
    raycast_render(raycaster, &camera, renderer, W, H, &background);
    for (int x = 0; x < W; x++) {
        TEST_ASSERT_EQUAL_INT(H / 5, count_column(x, RED, &first));
        TEST_ASSERT_EQUAL_INT((H - H / 5) / 2, first);
    }

    add_texture(GREEN);
    set_cells(10, 0, 1, MAP_SIZE, 0);
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    for (int x = 0; x < W; x++) {
        TEST_ASSERT_EQUAL_INT(H / 5, count_column(x, GREEN, &first));
        TEST_ASSERT_EQUAL_INT((H - H / 5) / 2, first);
    }
}

void test_adjacent_columns_use_distinct_rays(void) {
    /* The wall cell in front of the camera is wider than the view. */
    RaycastCamera   camera     = { 9.6f, 10.5f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int             background = BLACK;
    RaycastTexture* texture    = raycast_texture_create(2 * W, 1);
    for (int i = 0; i < texture->width; i++) {
        texture->pixels[i] = BLACK + i;
    }
    raycast_add_texture(raycaster, texture);
    raycaster->textured = 1;
    set_cells(10, 0, 1, MAP_SIZE, 0);
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    for (int x = 1; x < W; x++) {
        TEST_ASSERT_GREATER_THAN_INT(pixel(x - 1, H / 2), pixel(x, H / 2));
    }
}

void test_floor_meets_wall_base(void) {
    int             background = BLACK;
    RaycastTexture* front      = create_texture(GREEN);
    RaycastTexture* behind     = create_texture(BLUE);
    RaycastRect     frontRect  = { 0, 0, 10, MAP_SIZE };
    RaycastRect     behindRect = { 10, 0, 10, MAP_SIZE };
    add_texture(RED);
    raycast_add_floor(raycaster, front, &frontRect);
    raycast_add_ceiling(raycaster, front, &frontRect);
    raycast_add_floor(raycaster, behind, &behindRect);
    raycast_add_ceiling(raycaster, behind, &behindRect);
    set_cells(10, 0, 1, MAP_SIZE, 0);

    /* Every pixel shows the wall or the floor and ceiling in front of it, also for odd sizes. */
    for (int h = H - 3; h <= H; h++) {
        for (int i = 0; i < 10; i++) {
            RaycastCamera camera = { 9.7f - i * 0.61f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 60 };
            clear(YELLOW);
            raycast_render_textured(raycaster, &camera, renderer, W - 1, h, &background);
            TEST_ASSERT_EQUAL_INT((W - 1) * h, count_pixels(RED) + count_pixels(GREEN));
        }
    }
}

void test_walls_floors_and_sprites_align(void) {
    RaycastCamera   camera     = { 10.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int             background = BLACK;
    RaycastTexture* left       = create_texture(GREEN);
    RaycastTexture* right      = create_texture(BLUE);
    RaycastRect     leftRect   = { 0, 0, MAP_SIZE, 12 };
    RaycastRect     rightRect  = { 0, 12, MAP_SIZE, 8 };
    add_texture(RED);
    add_texture(YELLOW);
    raycast_add_floor(raycaster, left, &leftRect);
    raycast_add_floor(raycaster, right, &rightRect);
    set_cells(15, 0, 1, 12, 0);
    set_cells(15, 12, 1, 8, 1);
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);

    /* The line y = 12 is 2 units to the right of the camera and 5 units away at the wall. */
    TEST_ASSERT_EQUAL_HEX32(RED, pixel(111, H / 2));
    TEST_ASSERT_EQUAL_HEX32(YELLOW, pixel(112, H / 2));
    for (int y = H / 2 + H / 10; y < H; y++) {
        float depth  = (H / 2.0f) / (y + 0.5f - H / 2.0f);
        int   column = (int) (W / 2.0f * (1.0f + 2.0f / depth));
        if (column + 1 < W) {
            TEST_ASSERT_EQUAL_HEX32(GREEN, pixel(column - 1, y));
            TEST_ASSERT_EQUAL_HEX32(BLUE, pixel(column + 1, y));
        }
    }

    /* A sprite 4 units away is H / 4 pixels wide and centered on its position. */
    RaycastTexture* texture = add_texture(WHITE);
    raycast_add_sprite(raycaster, raycast_sprite_create(14.0f, 11.0f, texture, 0));
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_NOT_EQUAL(WHITE, pixel(84, H / 2));
    TEST_ASSERT_EQUAL_HEX32(WHITE, pixel(85, H / 2));
    TEST_ASSERT_EQUAL_HEX32(WHITE, pixel(114, H / 2));
    TEST_ASSERT_NOT_EQUAL(WHITE, pixel(115, H / 2));
}

void test_sprite_occlusion(void) {
    RaycastCamera   camera     = { 5.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int             background = BLACK;
    RaycastTexture* texture    = add_texture(WHITE);
    RaycastSprite*  sprite     = raycast_sprite_create(11.2f, 15.0f, texture, 0);
    add_texture(RED);
    raycast_add_sprite(raycaster, sprite);
    set_cells(10, 0, 1, MAP_SIZE, 1);
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_EQUAL_INT(0, count_pixels(WHITE));

    sprite->x = 9.8f;
    sprite->y = 14.0f;
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_GREATER_THAN_INT(0, count_pixels(WHITE));

    /* Transparent pixels show what is behind the sprite. */
    for (int i = 0; i < 4 * 4; i++) {
        texture->pixels[i] = 0x00FFFFFF;
    }
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_EQUAL_INT(W * H, count_pixels(RED) + count_pixels(BLACK));
}

void test_render_uses_fov_and_any_direction_length(void) {
    RaycastCamera   expectedCamera = { 10.0f, 5.0f, 0.0f, 1.0f, 0.0f, 0.0f, 90 };
    RaycastCamera   camera         = { 10.0f, 5.0f, 0.0f, 90.0f, 3.0f, 4.0f, 90 };
    int             background     = BLACK;
    int             expected[W];
    RaycastTexture* floor = create_texture(GREEN);
    RaycastRect     rect  = { 5, 5, 7, 4 };
    raycast_add_floor(raycaster, floor, &rect);
    add_texture(RED);
    set_cells(0, 10, 9, 1, 1);
    raycast_add_sprite(raycaster, raycast_sprite_create(11.0f, 8.0f, add_texture(WHITE), 0));

    for (int y = 0; y < H; y += 7) {
        raycast_render_textured(raycaster, &expectedCamera, renderer, W, H, &background);
        for (int x = 0; x < W; x++) {
            expected[x] = pixel(x, y);
        }
        raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
        for (int x = 0; x < W; x++) {
            TEST_ASSERT_EQUAL_HEX32(expected[x], pixel(x, y));
        }
    }
}

void test_render_with_unusual_camera(void) {
    int fovs[]     = { -90, 0, 1, 179, 180, 360 };
    int background = BLACK;
    int color      = BLUE;
    add_texture(RED);
    set_cells(10, 0, 1, MAP_SIZE, 0);
    for (int i = 0; i < 6; i++) {
        /* A zero direction is treated as (1, 0). */
        RaycastCamera camera = { 5.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, fovs[i] };
        raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
        TEST_ASSERT_EQUAL_HEX32(RED, pixel(W / 2, H / 2));
        raycast_render_2d(raycaster, &camera, renderer, W, 4.0f, &background, &color, &color);
    }
}

void test_render_close_to_wall_and_sprite(void) {
    float distances[] = { 0.0f, 1e-20f, 0.0001f, 0.01f };
    int   background  = BLACK;
    int   color       = RED;
    for (int i = 0; i < 4; i++) {
        RaycastCamera camera = { 1.0f + distances[i], 10.5f, -1.0f, 0.0f, 0.0f, 0.0f, 90 };
        raycaster->textured  = 0;
        set_cells(0, 0, 1, MAP_SIZE, color);
        raycast_render(raycaster, &camera, renderer, W, H, &background);
        TEST_ASSERT_EQUAL_INT(W * H, count_pixels(color));

        add_texture(GREEN);
        set_cells(0, 0, 1, MAP_SIZE, 0);
        raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
        TEST_ASSERT_EQUAL_INT(W * H, count_pixels(GREEN));
    }

    RaycastCamera  camera = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    RaycastSprite* sprite = raycast_sprite_create(0.0f, 0.0f, add_texture(WHITE), 0);
    raycast_add_sprite(raycaster, sprite);
    set_cells(0, 0, 1, MAP_SIZE, RAYCAST_EMPTY);
    for (int i = 1; i < 4; i++) {
        sprite->x = distances[i];
        raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
        TEST_ASSERT_EQUAL_INT(W * H, count_pixels(WHITE));
    }
}

void test_horizontal_sides_are_shaded(void) {
    RaycastCamera camera     = { 10.0f, 5.0f, 0.0f, 1.0f, 0.0f, 0.0f, 90 };
    int           background = BLACK;
    add_texture((int) 0xFFFF8040);
    set_cells(0, 10, MAP_SIZE, 1, 0);
    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_EQUAL_HEX32(0xFF7F4020, pixel(W / 2, H / 2));
}

void test_render_textured_overwrites_only_its_area(void) {
    RaycastCamera camera     = { 10.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int           background = 0x40102030;
    clear(YELLOW);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    raycast_render_textured(raycaster, &camera, renderer, W / 2, H / 2, &background);
    TEST_ASSERT_EQUAL_INT(W * H / 4, count_pixels(background));
    TEST_ASSERT_EQUAL_INT(W * H - W * H / 4, count_pixels(YELLOW));
    TEST_ASSERT_EQUAL_HEX32(background, pixel(W / 2 - 1, H / 2 - 1));
}

void test_missing_texture_uses_fallback(void) {
    RaycastCamera   camera     = { 5.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int             background = BLUE;
    RaycastRect     rect       = { 0, 0, MAP_SIZE, MAP_SIZE };
    RaycastTexture* texture    = add_texture(GREEN);
    raycast_add_floor(raycaster, texture, &rect);
    raycast_add_ceiling(raycaster, texture, &rect);
    set_cells(10, 0, 1, 10, 0);
    set_cells(10, 10, 1, 10, 7);
    raycaster->textures[0] = NULL;
    raycast_texture_destroy(texture);

    raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
    TEST_ASSERT_EQUAL_HEX32(0, pixel(W / 4, H / 2));
    TEST_ASSERT_EQUAL_HEX32(7, pixel(W * 3 / 4, H / 2));
    TEST_ASSERT_EQUAL_HEX32(BLUE, pixel(W / 2, 0));
    TEST_ASSERT_EQUAL_HEX32(BLUE, pixel(W / 2, H - 1));
}

void test_render_2d_fills_cells(void) {
    RaycastCamera camera     = { 10.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int           background = BLACK;
    int           wallColor  = YELLOW;
    set_cells(2, 3, 2, 1, RED);
    set_cells(4, 3, 1, 1, GREEN);

    clear(BLUE);
    raycast_render_2d(raycaster, &camera, renderer, W, 4.0f, &background, NULL, NULL);
    TEST_ASSERT_EQUAL_INT(2 * 4 * 4, count_pixels(RED));
    TEST_ASSERT_EQUAL_INT(4 * 4, count_pixels(GREEN));
    TEST_ASSERT_EQUAL_INT((MAP_SIZE * MAP_SIZE - 3) * 4 * 4, count_pixels(BLACK));
    TEST_ASSERT_EQUAL_HEX32(RED, pixel(2 * 4, 3 * 4));
    TEST_ASSERT_EQUAL_HEX32(GREEN, pixel(5 * 4 - 1, 4 * 4 - 1));

    /* Neighboring cells leave no gaps at fractional scales. */
    set_cells(0, 0, MAP_SIZE, MAP_SIZE, RED);
    for (int i = 0; i < MAP_SIZE * MAP_SIZE; i += 2) {
        raycaster->map[i] = GREEN;
    }
    clear(BLUE);
    raycast_render_2d(raycaster, &camera, renderer, W, 2.3f, NULL, NULL, NULL);
    TEST_ASSERT_EQUAL_INT(46 * 46, count_pixels(RED) + count_pixels(GREEN));

    /* Cells smaller than a pixel are still drawn. */
    clear(BLUE);
    raycast_render_2d(raycaster, &camera, renderer, W, 0.5f, NULL, NULL, NULL);
    TEST_ASSERT_EQUAL_INT(10 * 10, count_pixels(RED) + count_pixels(GREEN));

    /* Textured maps use the wall color, or leave walls undrawn without one. */
    raycaster->textured = 1;
    set_cells(0, 0, MAP_SIZE, MAP_SIZE, -1);
    set_cells(2, 3, 2, 1, 0);
    clear(BLUE);
    raycast_render_2d(raycaster, &camera, renderer, W, 4.0f, NULL, &wallColor, NULL);
    TEST_ASSERT_EQUAL_INT(2 * 4 * 4, count_pixels(YELLOW));
    TEST_ASSERT_EQUAL_INT(W * H - 2 * 4 * 4, count_pixels(BLUE));
    clear(BLUE);
    raycast_render_2d(raycaster, &camera, renderer, W, 4.0f, NULL, NULL, NULL);
    TEST_ASSERT_EQUAL_INT(W * H, count_pixels(BLUE));
}

void test_render_2d_rays_match_view(void) {
    /* With an odd fov the outer rays still span the whole view. */
    RaycastCamera camera     = { 5.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 53 };
    int           background = BLACK;
    int           rayColor   = RED;
    int           first;
    set_cells(15, 0, 1, MAP_SIZE, GREEN);
    raycast_render_2d(raycaster, &camera, renderer, 400, 6.0f, &background, NULL, &rayColor);

    /* One pixel before the wall, the rays span 2 * tan(fov / 2) times the depth. */
    int   count = count_column(15 * 6 - 1, RED, &first);
    float span  = 2.0f * tanf(53.0f * 3.14159265f / 360.0f) * 10.0f * 6.0f;
    TEST_ASSERT_INT_WITHIN(2, (int) span, count);
    TEST_ASSERT_INT_WITHIN(2, 10 * 6 - (int) (span / 2.0f), first);
    TEST_ASSERT_EQUAL_HEX32(GREEN, pixel(15 * 6 + 3, 10 * 6));
}

void test_render_ignores_missing_arguments(void) {
    RaycastCamera camera     = { 5.0f, 10.0f, 1.0f, 0.0f, 0.0f, 0.0f, 90 };
    int           background = BLACK;
    clear(BLUE);
    raycast_render(NULL, &camera, renderer, W, H, &background);
    raycast_render(raycaster, NULL, renderer, W, H, &background);
    raycast_render(raycaster, &camera, NULL, W, H, &background);
    raycast_render(raycaster, &camera, renderer, W, H, NULL);
    raycast_render(raycaster, &camera, renderer, 0, H, &background);
    raycast_render_textured(NULL, &camera, renderer, W, H, &background);
    raycast_render_textured(raycaster, NULL, renderer, W, H, &background);
    raycast_render_textured(raycaster, &camera, NULL, W, H, &background);
    raycast_render_textured(raycaster, &camera, renderer, W, H, NULL);
    raycast_render_textured(raycaster, &camera, renderer, W, -1, &background);
    raycast_render_2d(NULL, &camera, renderer, W, 1.0f, &background, NULL, NULL);
    raycast_render_2d(raycaster, NULL, renderer, W, 1.0f, &background, NULL, NULL);
    raycast_render_2d(raycaster, &camera, NULL, W, 1.0f, &background, NULL, NULL);
    raycast_render_2d(raycaster, &camera, renderer, W, 0.0f, &background, NULL, NULL);
    TEST_ASSERT_EQUAL_INT(W * H, count_pixels(BLUE));
}

void test_cast_along_wall_edge(void) {
    /* Walls that each ray runs along but does not enter */
    float cases[][5] = {
        /* x, y, angle, wall x, wall y */
        { 5.0f, 5.5f, 90.0f, 4, 8 },   { 5.0f, 5.5f, 270.0f, 4, 2 },  { 5.5f, 5.0f, 180.0f, 2, 4 },
        { 5.0f, 5.5f, -270.0f, 4, 8 }, { 5.5f, 5.0f, -180.0f, 2, 4 }, { 5.0f, 5.5f, -90.0f, 4, 2 },
        { 5.0f, 5.5f, 450.0f, 4, 8 },
    };
    for (int i = 0; i < 7; i++) {
        int        color = 0;
        RaycastHit hit;
        set_cells(0, 0, MAP_SIZE, MAP_SIZE, RAYCAST_EMPTY);
        set_cells((int) cases[i][3], (int) cases[i][4], 1, 1, RED);
        raycast_cast_textured(raycaster, cases[i][0], cases[i][1], cases[i][2], &hit);
        TEST_ASSERT_FALSE(hit.hit);
        TEST_ASSERT_EQUAL_FLOAT(
            0.0f,
            raycast_cast(raycaster, cases[i][0], cases[i][1], cases[i][2], &color));
    }
}

void test_cast_is_accurate_on_large_maps(void) {
    raycast_destroy(raycaster);
    raycaster = raycast_init(4000, 4000);
    TEST_ASSERT_NOT_NULL(raycaster);
    set_cells(3999, 0, 1, 4000, RED);
    set_cells(0, 3999, 4000, 1, RED);

    /* Every ray hits the far wall that the exact intersection gives. The last case is a ray that
     * passes close enough to a cell corner for accumulated rounding errors to change its path. */
    for (int i = 1; i <= 2000; i++) {
        float      x       = (i < 2000) ? 0.5f : 291.670013f;
        float      y       = (i < 2000) ? 0.5f : 958.003967f;
        float      angle   = (i < 2000) ? 0.045f * i : 39.3603592f;
        float      radians = angle * (3.14159265358979323846 / 180.0f);
        double     alongX  = (3999.0 - x) / cosf(radians);
        double     alongY  = (3999.0 - y) / sinf(radians);
        double     nearest = (alongX < alongY) ? alongX : alongY;
        RaycastHit hit;
        raycast_cast_textured(raycaster, x, y, angle, &hit);
        TEST_ASSERT_TRUE(hit.hit);
        TEST_ASSERT_EQUAL_INT(alongX < alongY ? 0 : 1, hit.side);
        TEST_ASSERT_FLOAT_WITHIN(0.001f, (float) nearest, hit.distance);
    }
}

void test_wall_textures_are_not_mirrored(void) {
    /* The left half of the texture is red and the right half green. */
    RaycastTexture* texture = add_texture(RED);
    add_texture(BLACK);
    for (int i = 0; i < 4 * 4; i++) {
        texture->pixels[i] = (i % 4 < 2) ? RED : GREEN;
    }
    set_cells(10, 10, 1, 1, 0);

    float views[][4] = {
        { 8.5f, 10.5f, 1, 0 },
        { 12.5f, 10.5f, -1, 0 },
        { 10.5f, 8.5f, 0, 1 },
        { 10.5f, 12.5f, 0, -1 },
    };
    int background = BLACK;
    for (int i = 0; i < 4; i++) {
        RaycastCamera camera = { views[i][0], views[i][1], views[i][2], views[i][3], 0, 0, 90 };
        raycast_render_textured(raycaster, &camera, renderer, W, H, &background);
        /* Horizontal faces are drawn at half brightness. */
        int red   = (views[i][2] != 0) ? RED : (int) 0xFF7F0000;
        int green = (views[i][2] != 0) ? GREEN : (int) 0xFF007F00;
        TEST_ASSERT_EQUAL_HEX32(red, pixel(W / 2 - 10, H / 2));
        TEST_ASSERT_EQUAL_HEX32(green, pixel(W / 2 + 10, H / 2));
    }
}

void test_render_2d_rays_stop_at_map_edge(void) {
    int background = BLACK;
    int rayColor   = RED;
    raycast_destroy(raycaster);
    raycaster            = raycast_init(10, 10);

    float positions[][2] = { { 5.0f, 5.0f }, { -1.0f, 5.0f } };
    for (int i = 0; i < 2; i++) {
        for (int dir = 0; dir < 4; dir++) {
            RaycastCamera camera = { positions[i][0],
                                     positions[i][1],
                                     (float) ((dir == 0) - (dir == 1)),
                                     (float) ((dir == 2) - (dir == 3)),
                                     0,
                                     0,
                                     90 };
            clear(BLUE);
            raycast_render_2d(raycaster, &camera, renderer, 50, 4.0f, &background, NULL, &rayColor);
            /* The map is 40 x 40 pixels. Nothing is drawn beside or below it. */
            TEST_ASSERT_EQUAL_INT(W * H - 40 * 40, count_pixels(BLUE));
            TEST_ASSERT_EQUAL_INT(i == 0, count_pixels(RED) > 0);
        }
    }
}
