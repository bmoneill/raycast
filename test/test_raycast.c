#include "unity.h"

#include "raycast/raycast.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define INIT(w, h) raycaster = raycast_init(w, h)

Raycaster* raycaster = NULL;

void       setUp(void) {}

void       tearDown(void) {
    raycast_destroy(raycaster);
    raycaster = NULL;
}

void test_raycast_init(void) {
    int w     = 100;
    int h     = 50;
    raycaster = raycast_init(w, h);
    TEST_ASSERT_NOT_NULL(raycaster);
    TEST_ASSERT_NOT_NULL(raycaster->map);
    TEST_ASSERT_EQUAL_INT(w, raycaster->width);
    TEST_ASSERT_EQUAL_INT(h, raycaster->height);
    for (int i = 0; i < w * h; i++) {
        TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->map[i]);
        TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->floorMap[i]);
        TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->ceilMap[i]);
    }
}

void test_raycast_init_invalid_size(void) {
    TEST_ASSERT_NULL(raycast_init(0, 10));
    TEST_ASSERT_NULL(raycast_init(10, 0));
    TEST_ASSERT_NULL(raycast_init(-2, -2));
    TEST_ASSERT_NULL(raycast_init(65536, 65537));
    TEST_ASSERT_EQUAL_INT(1, raycast_init_ptr(NULL, 10, 10));
}

void test_raycast_init_ptr_again(void) {
    INIT(4, 4);
    int color = 0xFF00FF00;
    raycast_draw(raycaster, &(RaycastRect){ 0, 0, 4, 4 }, &color);
    raycast_add_texture(raycaster, raycast_texture_create(2, 2));
    raycast_add_sprite(raycaster, raycast_sprite_create(1.5f, 1.5f, NULL, 0));

    TEST_ASSERT_EQUAL_INT(0, raycast_init_ptr(raycaster, 8, 6));
    TEST_ASSERT_EQUAL_INT(8, raycaster->width);
    TEST_ASSERT_EQUAL_INT(6, raycaster->height);
    TEST_ASSERT_EQUAL_INT(0, raycaster->textureCount);
    TEST_ASSERT_EQUAL_INT(0, raycaster->spriteCount);
    for (int i = 0; i < 8 * 6; i++) {
        TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->map[i]);
    }
}

void test_raycast_init_ptr_failure_keeps_contents(void) {
    INIT(4, 4);
    raycast_add_texture(raycaster, raycast_texture_create(2, 2));
    raycast_set_cell(raycaster, 3, 3, 0);

    TEST_ASSERT_EQUAL_INT(1, raycast_init_ptr(raycaster, 65536, 65537));
    TEST_ASSERT_EQUAL_INT(4, raycaster->width);
    TEST_ASSERT_EQUAL_INT(4, raycaster->height);
    TEST_ASSERT_EQUAL_INT(1, raycaster->textureCount);
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 3.5f, 3.5f));
    TEST_ASSERT_FALSE(raycast_collides(raycaster, 2.5f, 3.5f));
}

void test_raycast_destroy_ptr(void) {
    Raycaster local = { 0 };
    raycast_destroy_ptr(&local);
    raycast_destroy_ptr(NULL);

    for (int i = 0; i < 2; i++) {
        TEST_ASSERT_EQUAL_INT(0, raycast_init_ptr(&local, 4, 3));
        TEST_ASSERT_EQUAL_INT(0, raycast_add_texture(&local, raycast_texture_create(2, 2)));
        raycast_add_sprite(&local, raycast_sprite_create(1.5f, 1.5f, NULL, 0));

        raycast_destroy_ptr(&local);
        TEST_ASSERT_NULL(local.map);
        TEST_ASSERT_NULL(local.floorMap);
        TEST_ASSERT_NULL(local.ceilMap);
        TEST_ASSERT_NULL(local.textures);
        TEST_ASSERT_NULL(local.sprites);
        TEST_ASSERT_EQUAL_INT(0, local.width);
        TEST_ASSERT_EQUAL_INT(0, local.textureCount);
        TEST_ASSERT_EQUAL_INT(0, local.spriteCount);
    }
}

void test_raycast_draw(void) {
    INIT(100, 50);
    RaycastRect rect  = { 10, 5, 20, 10 };
    int         color = 0xFF00FF00;
    raycast_draw(raycaster, &rect, &color);
    for (int i = 0; i < rect.h; i++) {
        for (int j = 0; j < rect.w; j++) {
            int x = rect.x + j;
            int y = rect.y + i;
            TEST_ASSERT_EQUAL_INT(color, raycaster->map[y * raycaster->width + x]);
        }
    }
}

void test_raycast_erase(void) {
    INIT(100, 50);
    RaycastRect rect  = { 10, 5, 20, 10 };
    int         color = 0xFF00FF00;
    raycast_draw(raycaster, &rect, &color);
    raycast_erase(raycaster, &rect);
    for (int i = 0; i < rect.h; i++) {
        for (int j = 0; j < rect.w; j++) {
            int x = rect.x + j;
            int y = rect.y + i;
            TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->map[y * raycaster->width + x]);
        }
    }
}

void test_raycast_draw_negative_position(void) {
    INIT(4, 1);
    int color = 0xFF00FF00;
    raycast_draw(raycaster, &(RaycastRect){ -1.5f, 0, 3, 1 }, &color);
    TEST_ASSERT_EQUAL_INT(color, raycast_get_cell(raycaster, 0, 0));
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycast_get_cell(raycaster, 1, 0));
}

void test_raycast_draw_null(void) {
    INIT(2, 2);
    RaycastRect rect  = { 0, 0, 2, 2 };
    int         color = 0xFF00FF00;
    raycast_draw(NULL, &rect, &color);
    raycast_draw(raycaster, NULL, &color);
    raycast_draw(raycaster, &rect, NULL);
    raycast_erase(NULL, &rect);
    raycast_erase(raycaster, NULL);
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycast_get_cell(raycaster, 0, 0));
}

void test_raycast_cell(void) {
    INIT(4, 3);
    TEST_ASSERT_EQUAL_INT(0, raycast_set_cell(raycaster, 3, 2, 7));
    TEST_ASSERT_EQUAL_INT(7, raycast_get_cell(raycaster, 3, 2));
    TEST_ASSERT_EQUAL_INT(7, raycaster->map[2 * 4 + 3]);
    TEST_ASSERT_EQUAL_INT(1, raycast_set_cell(raycaster, 4, 0, 7));
    TEST_ASSERT_EQUAL_INT(1, raycast_set_cell(raycaster, 0, -1, 7));
    TEST_ASSERT_EQUAL_INT(1, raycast_set_cell(NULL, 0, 0, 7));
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycast_get_cell(raycaster, 0, 1));
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycast_get_cell(raycaster, 0, 3));
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycast_get_cell(NULL, 0, 0));
}

void test_raycast_set_textured(void) {
    INIT(2, 2);
    TEST_ASSERT_FALSE(raycaster->textured);
    raycast_set_textured(raycaster, 1);
    TEST_ASSERT_TRUE(raycaster->textured);
    raycast_set_textured(raycaster, 0);
    TEST_ASSERT_FALSE(raycaster->textured);
}

void test_raycast_texture_create_invalid_size(void) {
    TEST_ASSERT_NULL(raycast_texture_create(0, 4));
    TEST_ASSERT_NULL(raycast_texture_create(4, -1));
    TEST_ASSERT_NULL(raycast_texture_create(65536, 65537));
}

void test_raycast_add_texture(void) {
    INIT(2, 2);
    RaycastTexture* first  = raycast_texture_create(2, 2);
    RaycastTexture* second = raycast_texture_create(2, 2);
    TEST_ASSERT_EQUAL_INT(0, raycast_add_texture(raycaster, first));
    TEST_ASSERT_EQUAL_INT(1, raycast_add_texture(raycaster, second));
    TEST_ASSERT_EQUAL_INT(0, raycast_add_texture(raycaster, first));
    TEST_ASSERT_EQUAL_INT(2, raycaster->textureCount);
    TEST_ASSERT_EQUAL_INT(-1, raycast_add_texture(raycaster, NULL));
    TEST_ASSERT_EQUAL_INT(-1, raycast_add_texture(NULL, first));
}

void test_raycast_add_floor_and_ceiling(void) {
    INIT(4, 4);
    RaycastTexture* texture = raycast_texture_create(2, 2);
    RaycastRect     rect    = { 2, 2, 5, 5 };
    TEST_ASSERT_EQUAL_INT(0, raycast_add_floor(raycaster, texture, &rect));
    TEST_ASSERT_EQUAL_INT(0, raycast_add_ceiling(raycaster, texture, &rect));
    TEST_ASSERT_EQUAL_INT(0, raycast_add_texture(raycaster, texture));
    TEST_ASSERT_EQUAL_INT(1, raycaster->textureCount);
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            int expected = (x >= 2 && y >= 2) ? 0 : RAYCAST_EMPTY;
            TEST_ASSERT_EQUAL_INT(expected, raycaster->floorMap[y * 4 + x]);
            TEST_ASSERT_EQUAL_INT(expected, raycaster->ceilMap[y * 4 + x]);
        }
    }
    TEST_ASSERT_EQUAL_INT(1, raycast_add_floor(raycaster, NULL, &rect));
    TEST_ASSERT_EQUAL_INT(1, raycast_add_ceiling(raycaster, texture, NULL));
}

void test_raycast_remove_texture(void) {
    INIT(2, 1);
    RaycastTexture* first  = raycast_texture_create(2, 2);
    RaycastTexture* second = raycast_texture_create(2, 2);
    RaycastTexture* third  = raycast_texture_create(2, 2);
    RaycastSprite*  sprite = raycast_sprite_create(0.5f, 0.5f, first, 0);
    raycast_set_textured(raycaster, 1);
    raycast_add_sprite(raycaster, sprite);
    raycast_add_floor(raycaster, first, &(RaycastRect){ 0, 0, 1, 1 });
    raycast_add_floor(raycaster, second, &(RaycastRect){ 1, 0, 1, 1 });
    raycast_add_ceiling(raycaster, first, &(RaycastRect){ 0, 0, 2, 1 });
    raycast_set_cell(raycaster, 0, 0, 0);
    raycast_set_cell(raycaster, 1, 0, 1);

    TEST_ASSERT_EQUAL_INT(0, raycast_remove_texture(raycaster, first));
    TEST_ASSERT_EQUAL_INT(1, raycast_remove_texture(raycaster, first));
    raycast_texture_destroy(first);
    TEST_ASSERT_NULL(sprite->texture);
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->map[0]);
    TEST_ASSERT_EQUAL_INT(1, raycaster->map[1]);
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->floorMap[0]);
    TEST_ASSERT_EQUAL_INT(1, raycaster->floorMap[1]);
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->ceilMap[0]);
    TEST_ASSERT_EQUAL_INT(RAYCAST_EMPTY, raycaster->ceilMap[1]);

    TEST_ASSERT_EQUAL_INT(1, raycast_add_texture(raycaster, second));
    TEST_ASSERT_EQUAL_INT(0, raycast_add_texture(raycaster, third));
    TEST_ASSERT_EQUAL_INT(2, raycaster->textureCount);
}

void test_raycast_remove_texture_keeps_colors(void) {
    INIT(1, 1);
    RaycastTexture* texture = raycast_texture_create(2, 2);
    raycast_set_cell(raycaster, 0, 0, raycast_add_texture(raycaster, texture));
    TEST_ASSERT_EQUAL_INT(0, raycast_remove_texture(raycaster, texture));
    raycast_texture_destroy(texture);
    TEST_ASSERT_EQUAL_INT(0, raycast_get_cell(raycaster, 0, 0));
}

void test_raycast_texture_load_file(void) {
    const char*  path    = "test_raycast_texture.bmp";
    SDL_Surface* surface = SDL_CreateSurface(3, 2, SDL_PIXELFORMAT_BGR24);
    TEST_ASSERT_NOT_NULL(surface);
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            SDL_WriteSurfacePixel(surface, x, y, 10 * x, 20 * y, 200, 255);
        }
    }
    bool saved = SDL_SaveBMP(surface, path);
    SDL_DestroySurface(surface);
    TEST_ASSERT_TRUE(saved);

    RaycastTexture* texture = raycast_texture_load_file(path);
    remove(path);
    INIT(1, 1);
    TEST_ASSERT_EQUAL_INT(0, raycast_add_texture(raycaster, texture));
    TEST_ASSERT_EQUAL_INT(3, texture->width);
    TEST_ASSERT_EQUAL_INT(2, texture->height);
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            int expected = 0xFF0000C8 | (10 * x) << 16 | (20 * y) << 8;
            TEST_ASSERT_EQUAL_HEX32(expected, texture->pixels[y * 3 + x]);
        }
    }

    TEST_ASSERT_NULL(raycast_texture_load_file(path));
    TEST_ASSERT_NULL(raycast_texture_load_file(NULL));
}

void test_raycast_add_and_remove_sprite(void) {
    INIT(2, 2);
    RaycastSprite* first  = raycast_sprite_create(0.5f, 0.5f, NULL, 0);
    RaycastSprite* second = raycast_sprite_create(1.5f, 1.5f, NULL, 0);
    TEST_ASSERT_EQUAL_INT(0, raycast_add_sprite(raycaster, first));
    TEST_ASSERT_EQUAL_INT(0, raycast_add_sprite(raycaster, second));
    TEST_ASSERT_EQUAL_INT(0, raycast_add_sprite(raycaster, first));
    TEST_ASSERT_EQUAL_INT(2, raycaster->spriteCount);
    TEST_ASSERT_EQUAL_INT(1, raycast_add_sprite(raycaster, NULL));

    TEST_ASSERT_EQUAL_INT(0, raycast_remove_sprite(raycaster, first));
    TEST_ASSERT_EQUAL_INT(1, raycast_remove_sprite(raycaster, first));
    raycast_sprite_destroy(first);
    TEST_ASSERT_EQUAL_INT(1, raycaster->spriteCount);
    TEST_ASSERT_EQUAL_PTR(second, raycaster->sprites[0]);
}

void test_raycast_fractional_rects_match(void) {
    INIT(6, 1);
    RaycastTexture* texture = raycast_texture_create(2, 2);
    int             color   = 0xFF00FF00;
    RaycastRect     rects[]
        = { { 0.0f, 0.0f, 1.5f, 1.0f }, { 2.5f, 0.0f, 1.0f, 0.5f }, { 4.9f, 0.9f, 0.2f, 0.2f } };
    for (int i = 0; i < 3; i++) {
        raycast_draw(raycaster, &rects[i], &color);
        raycast_add_floor(raycaster, texture, &rects[i]);
        raycast_add_ceiling(raycaster, texture, &rects[i]);
    }
    int covered[] = { 1, 1, 1, 0, 1, 0 };
    for (int x = 0; x < 6; x++) {
        TEST_ASSERT_EQUAL_INT(covered[x], raycaster->map[x] == color);
        TEST_ASSERT_EQUAL_INT(covered[x], raycaster->floorMap[x] == 0);
        TEST_ASSERT_EQUAL_INT(covered[x], raycaster->ceilMap[x] == 0);
    }
}

void test_raycast_oversized_rects_are_clipped(void) {
    INIT(4, 4);
    RaycastTexture* texture = raycast_texture_create(2, 2);
    int             color   = 0xFF00FF00;
    RaycastRect     all     = { -1e30f, -5.0f, INFINITY, 1e30f };
    raycast_draw(raycaster, &all, &color);
    raycast_add_floor(raycaster, texture, &all);
    raycast_add_ceiling(raycaster, texture, &all);
    for (int i = 0; i < 16; i++) {
        TEST_ASSERT_EQUAL_INT(color, raycaster->map[i]);
        TEST_ASSERT_EQUAL_INT(0, raycaster->floorMap[i]);
        TEST_ASSERT_EQUAL_INT(0, raycaster->ceilMap[i]);
    }

    /* Rectangles that cover nothing */
    RaycastRect none[]
        = { { NAN, 0, 4, 4 },      { 0, 0, NAN, 4 },    { -INFINITY, 0, INFINITY, 4 },
            { INFINITY, 0, 4, 4 }, { 0, 0, -1e30f, 4 }, { 1e30f, 0, 4, 4 } };
    for (int i = 0; i < 6; i++) {
        raycast_erase(raycaster, &none[i]);
    }
    for (int i = 0; i < 16; i++) {
        TEST_ASSERT_EQUAL_INT(color, raycaster->map[i]);
    }
}

void test_raycast_init_ptr_resets_textured(void) {
    INIT(2, 2);
    raycast_set_textured(raycaster, 1);
    TEST_ASSERT_EQUAL_INT(0, raycast_init_ptr(raycaster, 2, 2));
    TEST_ASSERT_FALSE(raycaster->textured);
    raycast_set_cell(raycaster, 0, 0, -1); /* opaque white */
    TEST_ASSERT_TRUE(raycast_collides(raycaster, 0.5f, 0.5f));
}
