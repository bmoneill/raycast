<div align="center">
    <h1><b>raycast</b></h1>
    <h4>A Raycasting engine using SDL3.</h4>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/ci-linux.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/ci-linux.yml/badge.svg?branch=main" alt="Linux CI status" /></a>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/ci-macos.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/ci-macos.yml/badge.svg?branch=main" alt="macOS CI status" /></a>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/ci-windows.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/ci-windows.yml/badge.svg?branch=main" alt="Windows CI status" /></a>
    <a href="https://bmoneill.github.io/raycast"><img src="https://github.com/bmoneill/raycast/actions/workflows/doxygen.yml/badge.svg?branch=main" alt="Doxygen Status" /></a>
    <a href="https://github.com/bmoneill/raycast/actions/workflows/clang-format.yml"><img src="https://github.com/bmoneill/raycast/actions/workflows/clang-format.yml/badge.svg?branch=main" alt="Clang-format status" /></a>
</div>

## Table of Contents

- [Overview](#overview)
- [Building](#building)
- [Demos](#demos)
- [Testing](#testing)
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

- [CMake](https://cmake.org/) 3.31.6 or higher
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
the terms of the MIT License. See [LICENSE](LICENSE) for the license terms.
