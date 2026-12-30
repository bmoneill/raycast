#include "raycast/raycast.h"
#include "util.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CLAMP(x) (((x) < 0) ? 0 : (((x) > 255) ? 255 : (x)))

static RaycastTexture* create_brick_texture(int, int);
static RaycastTexture* create_checkered_texture(int, int);
static RaycastTexture* create_stone_texture(int, int);
static RaycastTexture* create_wood_texture(int, int);
static RaycastTexture* create_tile_texture(int, int);
static RaycastTexture* create_panel_texture(int, int);
static RaycastTexture* create_barrel_texture(int, int);
static int             add_texture(Raycaster*, RaycastTexture*);
static int             setup_scene(Raycaster*, int, int);

int                    texturedDemoMap[] = {
    1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1,  1,  -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1,  1,  -1, -1, 0,  0,  0,  0,  -1, -1, -1, -1, -1,
    -1, 2,  2,  2,  2,  -1, -1, 1,  1,  -1, -1, 0,  -1, -1, 0,  -1, -1, -1, -1, -1, -1, 2,  -1, -1,
    2,  -1, -1, 1,  1,  -1, -1, 0,  -1, -1, 0,  -1, -1, -1, -1, -1, -1, 2,  -1, -1, 2,  -1, -1, 1,
    1,  -1, -1, 0,  0,  0,  0,  -1, -1, -1, -1, -1, -1, 2,  2,  2,  2,  -1, -1, 1,  1,  -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1,  1,  -1, -1, -1, -1, -1, -1, -1,
    -1, 3,  3,  -1, -1, -1, -1, -1, -1, -1, -1, 1,  1,  -1, -1, -1, -1, -1, -1, -1, -1, 3,  3,  -1,
    -1, -1, -1, -1, -1, -1, -1, 1,  1,  -1, -1, -1, -1, -1, -1, -1, -1, 3,  3,  -1, -1, -1, -1, -1,
    -1, -1, -1, 1,  1,  -1, -1, -1, -1, -1, -1, -1, -1, 3,  3,  -1, -1, -1, -1, -1, -1, -1, -1, 1,
    1,  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1,  1,  -1, -1, 2,
    2,  2,  -1, -1, -1, -1, -1, -1, -1, -1, 0,  0,  0,  -1, -1, 1,  1,  -1, -1, 2,  -1, 2,  -1, -1,
    -1, -1, -1, -1, -1, -1, 0,  -1, 0,  -1, -1, 1,  1,  -1, -1, 2,  -1, 2,  -1, -1, -1, -1, -1, -1,
    -1, -1, 0,  -1, 0,  -1, -1, 1,  1,  -1, -1, 2,  2,  2,  -1, -1, -1, -1, -1, -1, -1, -1, 0,  0,
    0,  -1, -1, 1,  1,  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1,
    1,  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1,  1,  1,  1,  1,
    1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,
};

int main(int argc, char* argv[]) {
    int           w                        = 800;
    int           h                        = 600;
    int           mapWidth                 = 20;
    int           mapLength                = 20;
    int           fg                       = RED;
    int           bg                       = BLACK;
    int           bg2D                     = WHITE;
    int           wall2D                   = BLUE;
    SDL_Window*   window                   = NULL;
    SDL_Renderer* renderer                 = NULL;
    Raycaster*    raycaster                = NULL;
    int           running                  = 1;
    int           keys[SDL_SCANCODE_COUNT] = { 0 };
    int           draw                     = 1;
    RaycastCamera camera                   = { .posX   = 11.5f,
                                               .posY   = 11.5f,
                                               .dirX   = 1.0f,
                                               .dirY   = 0.0f,
                                               .planeX = 0.0f,
                                               .planeY = 1.0f,
                                               .fov    = 90 };
    SDL_Event     event;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "Failed to initialize SDL: %s\n", SDL_GetError());
        return 1;
    }

    if (!(window = SDL_CreateWindow("Raycaster Textured Demo", w, h, SDL_WINDOW_RESIZABLE))) {
        fprintf(stderr, "Failed to create window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    if (!(renderer = SDL_CreateRenderer(window, NULL))) {
        fprintf(stderr, "Failed to create renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    if (!(raycaster = raycast_init(mapWidth, mapLength))) {
        fprintf(stderr, "Failed to create raycaster\n");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    if (!setup_scene(raycaster, mapWidth, mapLength)) {
        fprintf(stderr, "Failed to set up the scene\n");
        raycast_destroy(raycaster);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    Uint64 ticks = SDL_GetTicksNS();
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = 0;
            } else if (event.type == SDL_EVENT_KEY_DOWN) {
                keys[event.key.scancode] = 1;
            } else if (event.type == SDL_EVENT_KEY_UP) {
                keys[event.key.scancode] = 0;
            } else if (event.type == SDL_EVENT_WINDOW_RESIZED
                       || event.type == SDL_EVENT_WINDOW_EXPOSED) {
                draw = 1;
            }
        }
        handle_keypresses(keys, &camera, raycaster, 6.0f, frame_time(&ticks), &draw);

        if (draw) {
            SDL_GetWindowSize(window, &w, &h);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            raycast_render_textured(raycaster, &camera, renderer, w, h, &bg);
            raycast_render_2d(raycaster, &camera, renderer, mapWidth, 5.0, &bg2D, &wall2D, &fg);
            SDL_RenderPresent(renderer);
            draw = 0;
        }

        SDL_Delay(16);
    }

    raycast_destroy(raycaster);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

/**
 * @brief Add a texture to the raycaster, which then owns it
 *
 * The texture is destroyed if it cannot be added.
 *
 * @param raycaster The raycaster to add the texture to
 * @param texture The texture to add, or NULL if it could not be created
 * @return int 1 on success, 0 on failure
 */
static int add_texture(Raycaster* raycaster, RaycastTexture* texture) {
    int count = raycaster->textureCount;
    raycast_add_texture(raycaster, texture);
    if (raycaster->textureCount == count) {
        raycast_texture_destroy(texture);
        return 0;
    }
    return 1;
}

/**
 * @brief Fill the raycaster with the demo's textures, map and sprite
 *
 * @param raycaster The raycaster to set up
 * @param mapWidth Width of the map
 * @param mapLength Length of the map
 * @return int 1 on success, 0 on failure
 */
static int setup_scene(Raycaster* raycaster, int mapWidth, int mapLength) {
    RaycastRect fullMap = { 0.0f, 0.0f, (float) mapWidth, (float) mapLength };

    // The IDs of the wall textures are the values used in texturedDemoMap
    if (!add_texture(raycaster, create_brick_texture(64, 64)) // 0
        || !add_texture(raycaster, create_stone_texture(64, 64)) // 1
        || !add_texture(raycaster, create_wood_texture(64, 64)) // 2
        || !add_texture(raycaster, create_checkered_texture(64, 64))) { // 3
        return 0;
    }

    RaycastTexture* floorTexture = create_tile_texture(64, 64);
    if (!add_texture(raycaster, floorTexture)) {
        return 0;
    }
    raycast_add_floor(raycaster, floorTexture, &fullMap);

    RaycastTexture* ceilTexture = create_panel_texture(64, 64);
    if (!add_texture(raycaster, ceilTexture)) {
        return 0;
    }
    raycast_add_ceiling(raycaster, ceilTexture, &fullMap);

    RaycastTexture* barrelTexture = create_barrel_texture(64, 64);
    if (!add_texture(raycaster, barrelTexture)) {
        return 0;
    }

    RaycastSprite* barrel = raycast_sprite_create(14.5f, 10.5f, barrelTexture, 1);
    raycast_add_sprite(raycaster, barrel);
    if (raycaster->spriteCount == 0) {
        raycast_sprite_destroy(barrel);
        return 0;
    }

    raycaster->textured = 1;
    for (int i = 0; i < mapWidth * mapLength; i++) {
        raycaster->map[i] = texturedDemoMap[i];
    }
    return 1;
}

/**
 * @brief Create a brick texture pattern
 *
 * @param width Width of the texture
 * @param height Height of the texture
 * @return RaycastTexture* The created brick texture
 */
static RaycastTexture* create_brick_texture(int width, int height) {
    RaycastTexture* texture = raycast_texture_create(width, height);
    if (!texture)
        return NULL;

    int brick_color  = 0xFF8B4513;
    int mortar_color = 0xFFD3D3D3;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            if (y % 8 == 0 || y % 8 == 7) {
                texture->pixels[y * width + x] = mortar_color;
            } else if ((y / 8) % 2 == 0) {
                if (x % 16 == 0 || x % 16 == 15) {
                    texture->pixels[y * width + x] = mortar_color;
                } else {
                    texture->pixels[y * width + x] = brick_color;
                }
            } else {
                if ((x + 8) % 16 == 0 || (x + 8) % 16 == 15) {
                    texture->pixels[y * width + x] = mortar_color;
                } else {
                    texture->pixels[y * width + x] = brick_color;
                }
            }
        }
    }

    return texture;
}

/**
 * @brief Create a checkered texture pattern
 *
 * @param width Width of the texture
 * @param height Height of the texture
 * @return RaycastTexture* The created checkered texture
 */
static RaycastTexture* create_checkered_texture(int width, int height) {
    RaycastTexture* texture = raycast_texture_create(width, height);
    if (!texture)
        return NULL;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            if ((x / 8 + y / 8) % 2 == 0) {
                texture->pixels[y * width + x] = WHITE;
            } else {
                texture->pixels[y * width + x] = BLACK;
            }
        }
    }

    return texture;
}

/**
 * @brief Create a stone texture pattern
 *
 * @param width Width of the texture
 * @param height Height of the texture
 * @return RaycastTexture* The created stone texture
 */
static RaycastTexture* create_stone_texture(int width, int height) {
    RaycastTexture* texture = raycast_texture_create(width, height);
    if (!texture)
        return NULL;

    int base_color = 0xFF808080;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int variation                  = ((x * 7 + y * 13) % 32) - 16;
            int r                          = CLAMP(((base_color >> 16) & 0xFF) + variation);
            int g                          = CLAMP(((base_color >> 8) & 0xFF) + variation);
            int b                          = CLAMP((base_color & 0xFF) + variation);
            texture->pixels[y * width + x] = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
    }

    return texture;
}

/**
 * @brief Create a wood texture pattern
 *
 * @param width Width of the texture
 * @param height Height of the texture
 * @return RaycastTexture* The created wood texture
 */
static RaycastTexture* create_wood_texture(int width, int height) {
    RaycastTexture* texture = raycast_texture_create(width, height);
    if (!texture)
        return NULL;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            // Create wood grain effect using sine wave
            float grain                    = sinf(x * 0.5f) * 20.0f;
            int   r                        = CLAMP(139 + (int) grain); // Base brown color
            int   g                        = CLAMP(90 + (int) grain);
            int   b                        = CLAMP(43 + (int) (grain * 0.5f));
            texture->pixels[y * width + x] = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
    }

    return texture;
}

/**
 * @brief Create a floor tile texture: light stone squares with darker grout lines.
 *
 * This texture is intended for flat floors.  It can be replaced by a file-loaded
 * texture via raycast_texture_load_file() without changing any other code.
 *
 * @param width  Width of the texture
 * @param height Height of the texture
 * @return RaycastTexture* The created tile texture
 */
static RaycastTexture* create_tile_texture(int width, int height) {
    RaycastTexture* texture = raycast_texture_create(width, height);
    if (!texture)
        return NULL;

    int tile_color  = 0xFFD2B48C; /* tan */
    int grout_color = 0xFF8B7355; /* darker tan / grout */
    int tile_size   = 16;
    int grout_width = 2;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int tx = x % tile_size;
            int ty = y % tile_size;
            if (tx < grout_width || ty < grout_width) {
                texture->pixels[y * width + x] = grout_color;
            } else {
                /* Slight variation to break up the uniform colour */
                int variation                  = ((tx * 3 + ty * 5) % 16) - 8;
                int r                          = CLAMP(((tile_color >> 16) & 0xFF) + variation);
                int g                          = CLAMP(((tile_color >> 8) & 0xFF) + variation);
                int b                          = CLAMP((tile_color & 0xFF) + variation);
                texture->pixels[y * width + x] = 0xFF000000 | (r << 16) | (g << 8) | b;
            }
        }
    }

    return texture;
}

/**
 * @brief Create a ceiling panel texture: dark grey metal panels with seam lines.
 *
 * This texture is intended for flat ceilings.  It can be replaced by a file-loaded
 * texture via raycast_texture_load_file() without changing any other code.
 *
 * @param width  Width of the texture
 * @param height Height of the texture
 * @return RaycastTexture* The created panel texture
 */
static RaycastTexture* create_panel_texture(int width, int height) {
    RaycastTexture* texture = raycast_texture_create(width, height);
    if (!texture)
        return NULL;

    int panel_color = 0xFF4A4A4A; /* dark grey */
    int seam_color  = 0xFF2A2A2A; /* near-black seams */
    int panel_w     = 32;
    int panel_h     = 16;
    int seam_width  = 1;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int px = x % panel_w;
            int py = y % panel_h;
            if (px < seam_width || py < seam_width) {
                texture->pixels[y * width + x] = seam_color;
            } else {
                int variation                  = ((px * 2 + py * 7) % 12) - 6;
                int r                          = CLAMP(((panel_color >> 16) & 0xFF) + variation);
                int g                          = CLAMP(((panel_color >> 8) & 0xFF) + variation);
                int b                          = CLAMP((panel_color & 0xFF) + variation);
                texture->pixels[y * width + x] = 0xFF000000 | (r << 16) | (g << 8) | b;
            }
        }
    }

    return texture;
}

/**
 * @brief Create a barrel texture for a sprite: wooden staves with metal bands.
 *
 * The barrel stands on the bottom edge of the texture.  The pixels around it are
 * left transparent.
 *
 * @param width  Width of the texture
 * @param height Height of the texture
 * @return RaycastTexture* The created barrel texture
 */
static RaycastTexture* create_barrel_texture(int width, int height) {
    RaycastTexture* texture = raycast_texture_create(width, height);
    if (!texture)
        return NULL;

    int wood_color    = 0xFF9C6B30; /* brown */
    int band_color    = 0xFF6E6E78; /* grey metal */
    int top           = height * 2 / 5;
    int barrel_height = height - top;

    for (int y = top; y < height; y++) {
        /* Vertical position on the barrel, from -1 at the top to 1 at the bottom */
        float v          = 2.0f * (y - top + 0.5f) / barrel_height - 1.0f;
        float half_width = width * (0.28f - 0.06f * v * v);
        int   is_band    = fabsf(fabsf(v) - 0.6f) < 0.1f;

        for (int x = 0; x < width; x++) {
            /* Horizontal position on the barrel, from -1 to 1 */
            float u = (x + 0.5f - width / 2.0f) / half_width;
            if (fabsf(u) > 1.0f)
                continue;

            int   color = is_band ? band_color : wood_color;
            float shade = 1.0f - 0.6f * u * u;
            if (!is_band && x % 6 == 0)
                shade *= 0.7f; /* gap between staves */

            int r                          = (int) (((color >> 16) & 0xFF) * shade);
            int g                          = (int) (((color >> 8) & 0xFF) * shade);
            int b                          = (int) ((color & 0xFF) * shade);
            texture->pixels[y * width + x] = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
    }

    return texture;
}
