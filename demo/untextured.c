#include "raycast/raycast.h"
#include "util.h"

#include <ctype.h>
#include <getopt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define MAP_WIDTH       10
#define MAP_HEIGHT      7
#define MAX_WINDOW_SIZE 16384

static int  demo(int, int, int, int);
static int  parse_size(const char*, int*);
static int  parse_color(const char*, int*);
static void usage(const char*);

int         demoMap[] = {
    GREEN,         GREEN,         PURPLE,        PURPLE,        PURPLE,        PURPLE,
    PURPLE,        PURPLE,        PURPLE,        PURPLE,        BLUE,          RAYCAST_EMPTY,
    RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY,
    RAYCAST_EMPTY, BLUE,          BLUE,          PURPLE,        BLUE,          BLUE,
    BLUE,          BLUE,          BLUE,          BLUE,          RAYCAST_EMPTY, BLUE,
    PURPLE,        RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY,
    RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, BLUE,          PURPLE,        RAYCAST_EMPTY,
    GREEN,         GREEN,         GREEN,         GREEN,         GREEN,         RAYCAST_EMPTY,
    RAYCAST_EMPTY, BLUE,          PURPLE,        RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY,
    RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, RAYCAST_EMPTY, BLUE,
    BLUE,          BLUE,          BLUE,          BLUE,          BLUE,          BLUE,
    BLUE,          BLUE,          BLUE,          BLUE,
};

int main(int argc, char* argv[]) {
    int w  = 800;
    int h  = 600;
    int fg = RED;
    int bg = BLACK;

    int opt;
    while ((opt = getopt(argc, argv, "w:h:f:b:v")) != -1) {
        int valid = 1;
        switch (opt) {
        case 'w':
            valid = parse_size(optarg, &w);
            break;
        case 'h':
            valid = parse_size(optarg, &h);
            break;
        case 'f':
            valid = parse_color(optarg, &fg);
            break;
        case 'b':
            valid = parse_color(optarg, &bg);
            break;
        case 'v':
            printf("libraycast %s\n", raycast_version());
            return 0;
        default:
            usage(argv[0]);
            return EXIT_FAILURE;
        }
        if (!valid) {
            fprintf(stderr, "Invalid value for -%c: %s\n", opt, optarg);
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }
    return demo(w, h, fg, bg);
}

/**
 * @brief Run the demo until the window is closed
 *
 * @param w Initial width of the window
 * @param h Initial height of the window
 * @param fg Color of the rays in the 2D view
 * @param bg Background color
 * @return int 0 on success, 1 if the demo could not start
 */
static int demo(int w, int h, int fg, int bg) {
    SDL_Window*   window                   = NULL;
    SDL_Renderer* renderer                 = NULL;
    Raycaster*    raycaster                = NULL;
    int           running                  = 1;
    int           keys[SDL_SCANCODE_COUNT] = { 0 };
    int           draw                     = 1;
    RaycastCamera camera                   = { .posX   = 8.5f,
                                               .posY   = 3.5f,
                                               .dirX   = -1.0f,
                                               .dirY   = 0.0f,
                                               .planeX = 0.0f,
                                               .planeY = -1.0f,
                                               .fov    = 90 };
    SDL_Event     event;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "Failed to initialize SDL: %s\n", SDL_GetError());
        return 1;
    }

    if (!(window = SDL_CreateWindow("Raycaster Demo", w, h, SDL_WINDOW_RESIZABLE))) {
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

    if (!(raycaster = raycast_init(MAP_WIDTH, MAP_HEIGHT))) {
        fprintf(stderr, "Failed to create raycaster\n");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    for (int i = 0; i < MAP_WIDTH * MAP_HEIGHT; i++) {
        raycaster->map[i] = demoMap[i];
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
        handle_keypresses(keys, &camera, raycaster, 3.0f, frame_time(&ticks), &draw);

        if (draw) {
            SDL_GetWindowSize(window, &w, &h);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);

            raycast_render(raycaster, &camera, renderer, w, h, &bg);
            raycast_render_2d(raycaster, &camera, renderer, w, 16.0f, &bg, NULL, &fg);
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
 * @brief Parse a window dimension in pixels
 *
 * @param arg Decimal number from 1 to MAX_WINDOW_SIZE
 * @param size Set to the parsed value on success
 * @return int 1 on success, 0 if arg is not a valid size
 */
static int parse_size(const char* arg, int* size) {
    char* end;
    long  value = strtol(arg, &end, 10);
    if (end == arg || *end != '\0' || value < 1 || value > MAX_WINDOW_SIZE) {
        return 0;
    }
    *size = (int) value;
    return 1;
}

/**
 * @brief Parse a hexadecimal ARGB color
 *
 * @param arg Hexadecimal number of up to 32 bits, with or without a leading 0x
 * @param color Set to the parsed value on success
 * @return int 1 on success, 0 if arg is not a valid color
 */
static int parse_color(const char* arg, int* color) {
    char*              end;
    unsigned long long value = strtoull(arg, &end, 16);
    // strtoull skips leading spaces and accepts a sign
    if (!isxdigit((unsigned char) arg[0]) || *end != '\0' || value > UINT32_MAX) {
        return 0;
    }
    *color = (int) value;
    return 1;
}

/**
 * @brief Print the command line options to stderr
 *
 * @param name Name the program was run as
 */
static void usage(const char* name) {
    fprintf(stderr,
            "Usage: %s [-w width] [-h height] [-f foreground_color] [-b background_color] [-v]\n",
            name);
}
