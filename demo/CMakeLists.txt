add_executable(untextured untextured.c util.c)
target_link_libraries(untextured raycast SDL3::SDL3)

add_executable(textured textured.c util.c)
target_link_libraries(textured raycast SDL3::SDL3)
