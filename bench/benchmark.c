#include "raycast/raycast.h"

#include <stdio.h>
#include <stdlib.h>

#define MAP_SIZE     20
#define TEXTURE_SIZE 64
#define FRAMES       360 // One full turn of the camera, a degree per frame
#define RUNS         5

typedef struct {
    int width;
    int height;
} Resolution;

static const Resolution resolutions[] = {
    { 320, 240 },   { 640, 480 },   { 800, 600 },   { 1280, 720 },
    { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 },
};

/**
 * @brief Create a checkered texture, which the raycaster then owns.
 */
static RaycastTexture* add_checkers(Raycaster* raycaster, int light, int dark) {
    RaycastTexture* texture = raycast_texture_create(TEXTURE_SIZE, TEXTURE_SIZE);
    if (!texture || raycast_add_texture(raycaster, texture) < 0) {
        raycast_texture_destroy(texture);
        return NULL;
    }
    for (int y = 0; y < TEXTURE_SIZE; y++) {
        for (int x = 0; x < TEXTURE_SIZE; x++) {
            texture->pixels[y * TEXTURE_SIZE + x] = ((x / 8 + y / 8) % 2) ? dark : light;
        }
    }
    return texture;
}

/**
 * @brief Create a walled room with a grid of pillars.
 *
 * Textured and untextured scenes have the same walls. The textured one also has a floor and a
 * ceiling. Neither has sprites.
 */
static Raycaster* create_scene(int textured) {
    Raycaster* raycaster = raycast_init(MAP_SIZE, MAP_SIZE);
    if (!raycaster) {
        return NULL;
    }

    int wall = (int) 0xFF0000FF;
    if (textured) {
        RaycastRect     map     = { 0.0f, 0.0f, MAP_SIZE, MAP_SIZE };
        RaycastTexture* walls   = add_checkers(raycaster, (int) 0xFFB0B0B0, (int) 0xFF606060);
        RaycastTexture* floor   = add_checkers(raycaster, (int) 0xFFD2B48C, (int) 0xFF8B7355);
        RaycastTexture* ceiling = add_checkers(raycaster, (int) 0xFF4A4A4A, (int) 0xFF2A2A2A);
        if (!walls || raycast_add_floor(raycaster, floor, &map)
            || raycast_add_ceiling(raycaster, ceiling, &map)) {
            raycast_destroy(raycaster);
            return NULL;
        }
        wall = 0; // ID of the first texture
        raycast_set_textured(raycaster, 1);
    }

    for (int y = 0; y < MAP_SIZE; y++) {
        for (int x = 0; x < MAP_SIZE; x++) {
            int border = x == 0 || y == 0 || x == MAP_SIZE - 1 || y == MAP_SIZE - 1;
            int pillar = x % 5 == 2 && y % 5 == 2;
            if (border || pillar) {
                raycast_set_cell(raycaster, x, y, wall);
            }
        }
    }
    return raycaster;
}

static int compare_doubles(const void* a, const void* b) {
    double da = *(const double*) a;
    double db = *(const double*) b;
    return (da > db) - (da < db);
}

/**
 * @brief Get the average frame time over one turn of the camera in milliseconds.
 */
static double time_turn(Raycaster* raycaster, SDL_Renderer* renderer, Resolution size) {
    RaycastCamera camera     = { .posX = 10.0f, .posY = 10.0f, .dirX = 1.0f, .fov = 90 };
    int           background = (int) 0xFF000000;
    Uint64        start      = SDL_GetTicksNS();

    for (int i = 0; i < FRAMES; i++) {
        if (raycaster->textured) {
            raycast_render_textured(raycaster,
                                    &camera,
                                    renderer,
                                    size.width,
                                    size.height,
                                    &background);
        } else {
            raycast_render(raycaster, &camera, renderer, size.width, size.height, &background);
        }
        SDL_FlushRenderer(renderer); // Draw now rather than when the queue is full
        raycast_rotate_camera(&camera, 2.0f * SDL_PI_F / FRAMES);
    }

    return (double) (SDL_GetTicksNS() - start) / SDL_NS_PER_MS / FRAMES;
}

/**
 * @brief Get the median frame time of several turns, or a negative value on failure.
 */
static double measure(Raycaster* raycaster, Resolution size) {
    SDL_Surface*  surface  = SDL_CreateSurface(size.width, size.height, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    double        result   = -1.0;

    if (renderer) {
        double times[RUNS];
        time_turn(raycaster, renderer, size); // Warm up
        for (int i = 0; i < RUNS; i++) {
            times[i] = time_turn(raycaster, renderer, size);
        }
        qsort(times, RUNS, sizeof(double), compare_doubles);
        result = times[RUNS / 2];
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    return result;
}

int main(void) {
    Raycaster* untextured = create_scene(0);
    Raycaster* textured   = create_scene(1);
    int        status     = (untextured && textured) ? EXIT_SUCCESS : EXIT_FAILURE;

    if (status == EXIT_SUCCESS) {
        printf("| Resolution | Untextured (ms) | Textured (ms) |\n");
        printf("|------------|----------------:|--------------:|\n");
    }
    for (size_t i = 0; status == EXIT_SUCCESS && i < SDL_arraysize(resolutions); i++) {
        Resolution size  = resolutions[i];
        double     plain = measure(untextured, size);
        double     full  = measure(textured, size);
        if (plain < 0.0 || full < 0.0) {
            fprintf(stderr, "Failed to create renderer: %s\n", SDL_GetError());
            status = EXIT_FAILURE;
            break;
        }
        char name[32];
        snprintf(name, sizeof(name), "%dx%d", size.width, size.height);
        printf("| %-10s | %15.2f | %13.2f |\n", name, plain, full);
        fflush(stdout);
    }

    raycast_destroy(untextured);
    raycast_destroy(textured);
    SDL_Quit();
    return status;
}
