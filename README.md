<div align="center">
    <h1><b>raycast</b></h1>
    <h4>A Raycasting engine using SDL3.</h4>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/ci-linux.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/ci-linux.yml/badge.svg?branch=main" alt="Linux CI status" /></a>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/ci-macos.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/ci-macos.yml/badge.svg?branch=main" alt="macOS CI status" /></a>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/ci-windows.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/ci-windows.yml/badge.svg?branch=main" alt="Windows CI status" /></a>
    <a href="https://bmoneill.github.io/raycast"><img src="https://github.com/bmoneill/raycast/actions/workflows/doxygen.yml/badge.svg?branch=main" alt="Doxygen Status" /></a>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/clang-format.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/clang-format.yml/badge.svg?branch=main" alt="Clang-format status" /></a>
    <a href="https://coveralls.io/github/bmoneill/raycast?branch=main"><img src="https://coveralls.io/repos/github/bmoneill/raycast/badge.svg?branch=main" alt="Coverage status" /></a>
</div>

## Table of Contents

- [Overview](#overview)
- [Building](#building)
- [Demos](#demos)
- [Example](#example)
- [Testing](#testing)
- [Benchmark](#benchmark)
- [Showcase](#showcase)
- [Documentation](#documentation)
- [Further Reading](#further-reading)
- [Bugs](#bugs)
- [License](#license)

<a name="overview"></a>
## Overview

This is a Raycasting engine using SDL3, with support for 3-D textured and untextured
rendering, as well as 2-D top-down "minimap" rendering. Textured rendering includes
floors, ceilings, and sprites.

<a name="building"></a>
## Building

### Requirements

- [CMake](https://cmake.org/) 3.16 or higher (3.24 on macOS if SDL3 is not installed)
- A C99-compatible C compiler (e.g. GCC, Clang)
- [SDL3](https://wiki.libsdl.org/SDL3/FrontPage)

If SDL3 is not installed, CMake downloads it from GitHub and builds it along with
the library.

### Linux / macOS / Windows (WSL or MinGW)

```shell
# build library and demo
cmake -S . -B build
cmake --build build

# install
cmake --install build
```

<a name="demos"></a>
## Demos

Demos will be located in the `build/demo` directory. `textured` renders textured walls,
floors, and ceilings. `untextured` renders walls in plain colors. Both draw a minimap
in the top left corner.

### Controls

| Key     | Action                |
|---------|-----------------------|
| `W`/`S` | Move forward/backward |
| `A`/`D` | Move left/right       |
| `Q`/`E` | Turn left/right       |

### Options

`untextured` takes the following options:

| Option      | Description                                            |
|-------------|--------------------------------------------------------|
| `-w width`  | Window width in pixels (default: 800)                  |
| `-h height` | Window height in pixels (default: 600)                 |
| `-f color`  | Color of the rays on the minimap (default: `FFFF0000`) |
| `-b color`  | Background color (default: `FF000000`)                 |
| `-v`        | Print the library version and exit                     |

Colors are hexadecimal ARGB values.

<a name="example"></a>
## Example

This program draws a room with a pillar in it and shows it until the window is closed.

```c
#include "raycast/raycast.h"

int main(int argc, char* argv[]) {
    int           background  = 0xFF000000;
    int           wallColor   = 0xFF0000FF;
    int           pillarColor = 0xFF00FF00;
    RaycastRect   map         = { 0.0f, 0.0f, 10.0f, 10.0f };
    RaycastRect   room        = { 1.0f, 1.0f, 8.0f, 8.0f };
    RaycastRect   pillar      = { 6.0f, 3.0f, 1.0f, 1.0f };
    SDL_Window*   window      = NULL;
    SDL_Renderer* renderer    = NULL;
    SDL_Event     event;

    // The direction is a unit vector. The plane is perpendicular to it, with length tan(fov / 2).
    RaycastCamera camera = { .posX   = 2.5f,
                             .posY   = 5.0f,
                             .dirX   = 1.0f,
                             .dirY   = 0.0f,
                             .planeX = 0.0f,
                             .planeY = 1.0f,
                             .fov    = 90 };

    if (!SDL_Init(SDL_INIT_VIDEO)
        || !SDL_CreateWindowAndRenderer("Example", 800, 600, 0, &window, &renderer)) {
        SDL_Log("Failed to start SDL: %s", SDL_GetError());
        return 1;
    }

    Raycaster* raycaster = raycast_init(10, 10);
    if (!raycaster) {
        SDL_Log("Failed to create raycaster");
        return 1;
    }

    // Fill the map with walls, then clear the room. Cleared cells are RAYCAST_EMPTY.
    raycast_draw(raycaster, &map, &wallColor);
    raycast_erase(raycaster, &room);
    raycast_draw(raycaster, &pillar, &pillarColor);

    while (SDL_WaitEvent(&event) && event.type != SDL_EVENT_QUIT) {
        raycast_render(raycaster, &camera, renderer, 800, 600, &background);
        SDL_RenderPresent(renderer);
    }

    raycast_destroy(raycaster);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
```

To build it, save it as `example.c` in the root of the repository and build the library.
Then, with SDL3 and pkg-config installed, run:

```shell
cc example.c -o example -Isrc build/src/libraycast_static.a $(pkg-config --cflags --libs sdl3) -lm
```

<a name="testing"></a>
## Testing

The tests also require [Ruby](https://www.ruby-lang.org/), which generates the test runner.

### Linux / macOS

```shell
git submodule update --init
cmake -S . -B build -DTEST=ON
cmake --build build
cd build
ctest --verbose
```

To run the tests with AddressSanitizer and UndefinedBehaviorSanitizer (GCC or Clang),
add `-DRAYCAST_SANITIZE=ON` to the first `cmake` command.

<a name="benchmark"></a>
## Benchmark

Frame times by resolution, on an Apple A18 Pro with 8 GB of memory, running macOS 27.3.1
on battery power, built with Apple clang 21 in Release mode:

| Resolution | Untextured (ms) | Textured (ms) |
|------------|----------------:|--------------:|
| 320x240    |            0.03 |          0.20 |
| 640x480    |            0.07 |          0.76 |
| 800x600    |            0.11 |          1.21 |
| 1280x720   |            0.37 |          2.47 |
| 1920x1080  |            0.84 |          5.88 |
| 2560x1440  |            2.03 |         12.16 |
| 3840x2160  |            4.27 |         28.24 |

Each value is the average frame time over one full turn of the camera (360 frames) in a
20x20 room with pillars, and the median of 5 such turns. Frames are drawn with SDL's
software renderer into an offscreen surface, so the times leave out presenting to a window
and vsync, and do not show what a GPU renderer would do. The textured scene has 64x64
textures on the walls, floor and ceiling. The untextured scene has the same walls but no
floor or ceiling. Neither has sprites or a minimap.

The machine was not idle, and other runs on it were slower, so treat these as a rough guide.
To measure on your own machine (Linux or macOS):

```shell
bench/run.sh
```

It builds into `build-bench` and prints a table like the one above.

<a name="showcase"></a>
## Showcase

![Textured 3D View](https://github.com/bmoneill/largegifs/blob/main/raycast-demo.gif?raw=true)

<a name="documentation"></a>
## Documentation

[Library documentation is available here](https://bmoneill.github.io/raycast/).

<a name="further-reading"></a>
## Further Reading

- [Lode's Computer Graphics Tutorial](https://lodev.org/cgtutor/raycasting.html)

<a name="bugs"></a>
## Bugs

If you find a bug, submit an issue, PR, or email me with a description and/or patch.

<a name="license"></a>
## License

Copyright (c) 2025-2026 Ben O'Neill <ben@oneill.sh>. This work is released under
the terms of the MIT License. See [LICENSE](https://github.com/bmoneill/raycast/blob/main/LICENSE)
for the license terms.
