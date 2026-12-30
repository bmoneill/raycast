add_executable(untextured untextured.c util.c)
target_link_libraries(untextured raycast_static)

add_executable(textured textured.c util.c)
target_link_libraries(textured raycast_static)

# Both demos are in the same directory
Copy_SDL3(textured)
