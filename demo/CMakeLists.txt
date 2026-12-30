add_executable(untextured untextured.c util.c)
target_link_libraries(untextured raycast_static)

add_executable(textured textured.c util.c)
target_link_libraries(textured raycast_static)
