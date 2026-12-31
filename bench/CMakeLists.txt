add_executable(benchmark benchmark.c)
target_link_libraries(benchmark raycast_static)
Copy_SDL3(benchmark)
