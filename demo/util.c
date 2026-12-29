#include "util.h"

/**
 * @brief Move and rotate the camera according to the keys that are held down
 *
 * @param keys Key states indexed by scancode, non-zero if held down
 * @param camera The camera to update
 * @param raycaster The raycaster used for collision checks
 * @param speed Distance to move per call, in map cells
 * @param draw Set to 1 if the camera was updated
 */
void handle_keypresses(
    int* keys, RaycastCamera* camera, Raycaster* raycaster, float speed, int* draw) {
    if (keys[SDL_SCANCODE_W]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_FORWARD, speed);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_S]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_BACKWARD, speed);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_A]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_LEFT, speed);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_D]) {
        raycast_move_camera_with_collision(raycaster, camera, RAYCAST_RIGHT, speed);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_Q]) {
        raycast_rotate_camera(camera, -0.1f);
        *draw = 1;
    }
    if (keys[SDL_SCANCODE_E]) {
        raycast_rotate_camera(camera, 0.1f);
        *draw = 1;
    }
}
