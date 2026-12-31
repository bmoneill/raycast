cmake_minimum_required(VERSION 3.16...3.31)
project("libraycast" VERSION 0.1.0 LANGUAGES C)

# Whether raycast is built on its own or added by another project
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(RAYCAST_TOP_LEVEL ON)
else()
  set(RAYCAST_TOP_LEVEL OFF)
endif()

option(TEST "Build tests" OFF)
option(RAYCAST_BENCHMARK "Build the benchmark" OFF)
option(RAYCAST_WERROR "Treat compiler warnings as errors" OFF)
option(RAYCAST_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(RAYCAST_COVERAGE "Build with code coverage instrumentation (GCC or Clang)" OFF)
option(RAYCAST_INSTALL "Generate install rules" ${RAYCAST_TOP_LEVEL})

if(RAYCAST_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

# SDL3
include(FetchContent)
function(include_dependency libName gitURL gitTag)
  FetchContent_Declare(${libName}
            GIT_REPOSITORY ${gitURL}
            GIT_TAG        ${gitTag}
            GIT_SHALLOW    TRUE
            GIT_PROGRESS   TRUE
    )

  FetchContent_MakeAvailable(${libName})
endfunction()
if(NOT TARGET SDL3::SDL3)
  find_package(SDL3 QUIET)
endif()
if(NOT TARGET SDL3::SDL3)
  message(STATUS "Getting SDL3 from Github")
  # Install SDL3 next to raycast, since the installed library needs it
  set(SDL_INSTALL ${RAYCAST_INSTALL})
  set(SDL_TEST_LIBRARY OFF)
  set(RAYCAST_FETCHED_SDL3 ON)
  include_dependency(SDL3 https://github.com/libsdl-org/SDL.git release-3.2.18)
else()
  message(STATUS "Using local SDL3")
endif()

# C standard
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99 -pedantic -D_DEFAULT_SOURCE -D_BSD_SOURCE -D_XOPEN_SOURCE=700 -D_FILE_OFFSET_BITS=64")

# Warnings
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Wpedantic")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -Wno-missing-field-initializers")

if(RAYCAST_WERROR)
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Werror")
endif()

# Set after SDL3 is fetched, so that only raycast's own code is instrumented
if(RAYCAST_SANITIZE)
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer")
endif()

if(RAYCAST_COVERAGE)
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} --coverage")
endif()

# Windows only finds a fetched SDL3.dll if it is next to the program
function(Copy_SDL3 target)
  if(WIN32 AND TARGET SDL3-shared)
    add_custom_target(${target}_sdl3 ALL
              COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3-shared> $<TARGET_FILE_DIR:${target}>
      )
    add_dependencies(${target}_sdl3 SDL3-shared ${target})
  endif()
endfunction()

function(Build_Benchmark)
  add_subdirectory(bench)
endfunction()

function(Build_Demo)
  add_subdirectory(demo)
endfunction()

function(Build_Library)
  add_subdirectory(src)
endfunction()

function(Build_Tests)
  add_subdirectory(external)
  add_subdirectory(test)
endfunction()

Build_Library()
if(RAYCAST_TOP_LEVEL)
  Build_Demo()
  if(RAYCAST_BENCHMARK)
    Build_Benchmark()
  endif()
  if(TEST)
    include(CTest)
    Build_Tests()
  endif()
endif()
